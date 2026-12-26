"""Build and check standalone, owner-bound Bank 2 game packages."""
import hashlib
import json
from pathlib import Path
import re
import shutil
import struct
from tempfile import TemporaryDirectory

from native import ROOT, link_image

CAPACITY = 1024 * 1024 - 256
HEADER = struct.Struct("<4sHH7I32s64s124x")
MANIFEST = struct.Struct("<8sI32s64s")
TAG = b"EVOXIP02"


def project_options(folder):
    config = folder / "flash.json"
    if not config.exists():
        return {}
    options = json.loads(config.read_text(encoding="utf-8"))
    if not isinstance(options, dict) or set(options) - {"asset", "cache_bytes", "block_bytes"}:
        raise ValueError(f"Expected a flash.json object with optional asset, cache_bytes and block_bytes in {folder}")
    if "asset" in options:
        if not isinstance(options["asset"], str):
            raise ValueError("asset must name a file in the project")
        asset = (folder / options["asset"]).resolve()
        if folder.resolve() not in asset.parents or not asset.is_file():
            raise ValueError("asset must name a file inside the project")
        options["asset"] = asset
    return dict(flash=True, **options)


def digest(path):
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(65536), b""):
            result.update(chunk)
    return result.digest()


def bundle(image):
    """Delivery order. Recognize only SDK launchers and derive paths locally."""
    if image.suffix.lower() != ".evo" or image.stat().st_size < MANIFEST.size:
        return [image]
    with image.open("rb") as stream:
        stream.seek(-MANIFEST.size, 2)
        tag, size, expected, name = MANIFEST.unpack(stream.read())
    if tag != TAG:
        return [image]
    evx = image.with_suffix(".evx")
    if name.rstrip(b"\0") != evx.name.encode("utf-8") or size > CAPACITY or size <= HEADER.size:
        raise ValueError("Invalid or renamed EVX launcher. Keep the original build filenames.")
    if evx.is_symlink() or evx.stat().st_size != size or digest(evx) != expected:
        raise ValueError(f"{evx} does not match {image}. Rebuild the game.")
    with evx.open("rb") as stream:
        magic, version, header, total, engine, entry, offset, cached, full, block, sha, filename = HEADER.unpack(stream.read(HEADER.size))
    if ((magic, version, header, total, entry) != (b"EVX1", 2, HEADER.size, size, HEADER.size)
            or engine < 2 or offset != (entry + engine + 31) & ~31 or offset + cached != total
            or cached > full or not block or cached % block):
        raise ValueError(f"Invalid engine layout in {evx}")
    if not full:
        return [evx, image]
    evd = image.with_suffix(".evd")
    if (filename.rstrip(b"\0") != evd.name.encode("utf-8") or evd.is_symlink()
            or evd.stat().st_size != full or digest(evd) != sha):
        raise ValueError(f"{evd} does not match {evx}. Rebuild the game.")
    return [evd, evx, image]


def build_flash(image, arguments, asset, block_bytes, cache_bytes):
    if not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_ -]{0,54}", image.stem):
        raise ValueError("Use a simple ASCII game name of up to 55 characters")
    if type(block_bytes) is not int or not 1 <= block_bytes <= 0xffffffff:
        raise ValueError("block_bytes must be a positive 32-bit integer")
    if cache_bytes is not None and (type(cache_bytes) is not int or cache_bytes < 0):
        raise ValueError("cache_bytes must be a nonnegative integer")
    if asset is None and (cache_bytes is not None or block_bytes != 1):
        raise ValueError("An asset file is required for cache sizing")
    with TemporaryDirectory(dir=image.parent) as tmp:
        work = Path(tmp)
        launcher = work / image.name
        evx, evd = launcher.with_suffix(".evx"), launcher.with_suffix(".evd")
        engine = work / (image.stem + ".engine.bin")
        link_image(engine, ["-DEVO_FLASH_BUILD=1", ROOT / "runtime/flash_entry.c", *arguments],
                   "flash.ld", 0x08100101, CAPACITY - HEADER.size)
        code = engine.read_bytes()
        offset = (HEADER.size + len(code) + 31) & ~31
        room = CAPACITY - offset
        full, prefix, sha, name = 0, b"", bytes(32), ""
        if asset is not None:
            asset = Path(asset)
            full = asset.stat().st_size
            if not 0 < full <= 0xffffffff:
                raise ValueError("The data file must contain 1 to 4294967295 bytes")
            n = min(full, room) // block_bytes * block_bytes if cache_bytes is None else cache_bytes
            if n > min(full, room) or n % block_bytes:
                raise ValueError(f"Asset prefix must fit {min(full, room)} bytes and contain whole blocks")
            shutil.copyfile(asset, evd)
            name, sha = evd.name, digest(evd)
            with evd.open("rb") as stream:
                prefix = stream.read(n)
        header = HEADER.pack(b"EVX1", 2, HEADER.size, offset + len(prefix), len(code),
                             HEADER.size, offset, len(prefix), full, block_bytes, sha, name.encode())
        payload = (header + code).ljust(offset, b"\xff") + prefix
        evx.write_bytes(payload)
        values = ",".join(str(b) for b in hashlib.sha256(payload).digest())
        (work / "evx_manifest.h").write_text(
            f'#define EVX_BYTES {len(payload)}u\n#define EVX_DIGEST {{{values}}}\n'
            f'#define EVX_NAME "{evx.name}"\n#define EVX_ASSET_NAME "{name}"\n'
            f'#define EVX_ASSET_BYTES {full}u\n', encoding="ascii")
        link_image(launcher, ["-Os", "-ffreestanding", "-nostdlib", "-I", work,
                              ROOT / "runtime/bootstrap.c", "-lgcc"],
                   "bootstrap.ld", 0x24000001, 32768)
        outputs = bundle(launcher)
        for path in [engine.with_suffix(".elf"), launcher.with_suffix(".elf"), *outputs]:
            path.replace(image.parent / path.name)
        print(f"Bank 2: {len(payload):,}/{CAPACITY:,} bytes, engine {len(code):,}, "
              f"asset prefix {len(prefix):,}/{full:,}")
