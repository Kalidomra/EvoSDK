"""Build one standalone Evo SDK ZIP from an explicit public file list."""
import hashlib
import subprocess
import sys
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from evo import ROOT, EXAMPLES, build
from tools.flash import bundle

FILES = (
    "include/evo_flash.h", "runtime/flash.ld", "runtime/flash_entry.c",
    "runtime/bootstrap.ld", "runtime/bootstrap.c", "tools/flash.py",
    "examples/FlashDemo/flash.json", "docs/FLASH.md", "docs/EMULATORS.md",
    "examples/RomLaunch/Emulator.cfg",
    "LICENSE", "native.py", "starter.c", "docs/API.md", "NATIVE.md",
    "include/evo_pico9918.h", "docs/PICO9918.md", "docs/CHANGES.md", "docs/LAUNCH.md", "PicoTest.c", "tools/test_pico9918.c",
    "include/evo_api.h", "include/evo_esp.h", "include/evo_lcd.h", "runtime/evo.ld",
    ".gitattributes", ".gitignore", ".vscode/tasks.json", "Build Examples.bat", "Create Project.bat",
    "README.md", "AGENTS.md", "evo.py", "docs/GUIDE.md",
    "docs/TESTING.md", "docs/examples.svg",
    "include/evo.h", "include/evo_fujinet.h", "runtime/evo.c", "runtime/start.c", "runtime/memory.c",
    "tools/__init__.py", "tools/checks.py", "tools/preview.c", "tools/preview.py",
    "tools/package.py", "tools/deploy.py", "tools/gallery.py", "tools/preview_lcd.h",
    *(f"examples/{name}/main.c" for name in EXAMPLES),
    "examples/MouseTest/README.md", "examples/InputMonitor/README.md", "examples/GamepadTest/README.md",
    "examples/USBDetective/README.md",
    *(f"examples/Sonic/{file}" for file in (
        "README.md", "ZOT_CHANGES.md", "zot-evosd.patch", "build.py", "profile.h", "api_compat.h",
        "evo_main.c", "sms.c", "sms.h", "video.c", "video.h", "pacing.c", "pacing.h",
        "evo_download_bar.h", "evo_game_download.h",
    )),
)


def archive(dest, entries):
    with ZipFile(dest, "w") as out:
        for name, data in sorted(entries.items()):
            info = ZipInfo(f"EvoSDK/{name}")
            info.compress_type = ZIP_DEFLATED
            info.create_system = 3
            info.external_attr = 0o100644 << 16
            out.writestr(info, data)
    with ZipFile(dest) as check:
        if check.testzip() or len(check.namelist()) != len(entries):
            raise ValueError(f"Archive check failed for {dest}")
    return hashlib.sha256(dest.read_bytes()).hexdigest() + "  " + dest.name


def main():
    subprocess.run([sys.executable, ROOT / "evo.py", "test"], check=True)
    subprocess.run([sys.executable, "native.py", "build/Starter.evo", "--",
                    "-std=c11", "-Os", "starter.c"], cwd=ROOT, check=True)
    subprocess.run([sys.executable, "native.py", "build/PicoTest.evo", "--",
                    "-std=c11", "-Os", "PicoTest.c"], cwd=ROOT, check=True)
    entries = {}
    for name in FILES:
        path = ROOT / name
        if ROOT not in path.resolve().parents or path.is_symlink():
            raise ValueError(f"Unexpected file location for {name}")
        data = path.read_text(encoding="utf-8")
        if name.endswith(".bat"):
            data = data.replace("\n", "\r\n")
        entries[name] = data.encode("utf-8")
    games = {}
    for name in EXAMPLES:
        dest = f"SD/Evo Games/{name}"
        if name == "RomLaunch":
            dest = "SD/Evo Emulators/RomLaunch/System"
            games[f"{dest}/Emulator.cfg"] = entries["examples/RomLaunch/Emulator.cfg"]
        for file in bundle(build(name)):
            games[f"{dest}/{file.name}"] = file.read_bytes()
    games["SD/Evo Games/PicoTest/PicoTest.evo"] = (ROOT / "build/PicoTest.evo").read_bytes()
    out = ROOT / "dist"
    out.mkdir(exist_ok=True)
    print(archive(out / "EvoSDK.zip", {**entries, **games}))


if __name__ == "__main__":
    main()
