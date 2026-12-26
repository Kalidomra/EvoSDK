"""Direct LAN deployment using only the Python standard library."""
from contextlib import closing, suppress
from http.client import HTTPConnection, HTTPException
from ipaddress import IPv4Address
from pathlib import Path
from tools.flash import bundle
import re
import secrets
import struct


class SDRequestError(OSError):
    def __init__(self, message):
        self.detail = message
        super().__init__({
            "SD card returned FatFs error 6.": "Invalid SD name or unsupported launch path.",
            "SD card returned FatFs error 7.": "Access denied. Return to the local SD browser.",
            "SD card returned FatFs error 8.": "File exists. Use --replace to overwrite it.",
            "SD card returned FatFs error 19.": "Update the main firmware for LAN deployment.",
        }.get(message, message))


def upload(send, source, path, replace):
    with source.open("rb") as file:
        token = secrets.token_bytes(16)
        offset = 0
        try:
            if send(12, path, int(replace), token) != bytes(5):
                raise OSError("Unexpected initial upload status")
            while True:
                block = file.read(32768)
                if not block:
                    break
                send(13, path, offset, token + block)
                offset += len(block)
            if offset != source.stat().st_size:
                raise OSError("Local file size changed during upload")
            send(14, path, offset, token)
        except (OSError, HTTPException, KeyboardInterrupt):
            with suppress(OSError, HTTPException):
                send(15, path, 0, token)
            raise
    print(f"Saved to SD: {path} ({offset} bytes)")


def transfer(http, source, path, launch, replace):
    files = bundle(source) if source else []
    if len(files) > 1 and path.rsplit("/", 1)[-1] != source.name:
        raise ValueError("Keep the flash build's original filename when using --dest")
    http.request("GET", "/v1/status")
    response = http.getresponse()
    response.read()
    device = response.getheader("X-EvoSD-Id", "")
    # Current firmware returns status in the headers with an empty 204 reply.
    if response.status not in (200, 204) or not re.fullmatch("[a-fA-F0-9]{12}", device):
        raise OSError("Expected an EvoSD with current LAN firmware")
    if response.getheader("X-EvoSD-Mode") != "menu":
        raise OSError("Return to the local EvoSD browser")
    if source and response.getheader("X-EvoSD-SD-Stream") != "1":
        raise OSError("Update the ESP32 firmware for streamed SD uploads")

    def send(op, name, argument=0, data=b""):
        encoded = name.encode("cp850")
        body = struct.pack("<BIH", op, argument, len(encoded)) + encoded + data
        http.request("POST", "/v1/sd-stream" if op == 13 else "/v1/sd", body,
                     {"X-EvoSD-Id": device, "Content-Type": "application/octet-stream"})
        reply = http.getresponse()
        result = reply.read()
        if reply.status != 200:
            raise SDRequestError(result.decode(errors="replace").strip() or f"HTTP {reply.status}")
        return result

    if launch:
        send(16, path, 0)  # Check support before any SD changes.
    if source:
        parent = ""
        for part in path.split("/")[1:-1]:
            parent += "/" + part
            try:
                send(6, parent)
            except SDRequestError as error:
                if error.detail != "SD card returned FatFs error 8.":
                    raise
        # Commit dependencies first. Never launch after a partial transfer.
        for item in files:
            target = path if item == source else path.rsplit("/", 1)[0] + "/" + item.name
            upload(send, item, target, replace)
    if launch:
        send(16, path, 1)
        print(f"Launch accepted: {path}")


def deploy(args, build, project):
    address = str(IPv4Address(args.ip))
    target = args.target
    launch = args.command != "upload"
    source = None
    if args.command == "launch" and target.startswith("/"):
        path = target
    elif args.command != "launch" and (Path(target).suffix or Path(target).is_file()):
        source = Path(target)
        folder = "/ColecoVision" if source.suffix.lower() in (".rom", ".bin", ".col") else "/Evo Games/" + source.stem
        path = args.dest or f"{folder}/{source.name}"
    else:
        project(target)  # Validate project names even for launch-only requests.
        path = getattr(args, "dest", None) or f"/Evo Games/{target}/{target}.evo"
        if args.command != "launch":
            source = build(target)
    if (not path.startswith("/") or len(path.encode("cp850")) > (511 if launch else 767)
            or any(not part or len(part) > 255 or part.endswith((".", " "))
                   or re.search(r'[\x00-\x1f:\\*?"<>|]', part) for part in path.split("/")[1:])):
        raise ValueError("Expected an absolute SD filename such as /Evo Games/Test/Test.evo")
    if source and not int(launch) <= source.stat().st_size <= 0xffffffff:
        raise ValueError("Invalid upload size")
    try:
        with closing(HTTPConnection(address, 8765, timeout=10)) as http:
            transfer(http, source, path, launch, getattr(args, "replace", False))
    except HTTPException as error:
        raise OSError(f"EvoSD HTTP request failed: {error}") from error
