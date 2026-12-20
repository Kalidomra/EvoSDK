"""Link your own _start and sources for Evo API v2."""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
VERSION = "development"


def tool(name):
    exe = "arm-none-eabi-" + name + (".exe" if os.name == "nt" else "")
    override = os.getenv("EVO_ARM_BIN")
    path = Path(override) / exe if override else shutil.which(exe)
    if not path and os.name == "nt" and os.getenv("LOCALAPPDATA"):
        bundles = Path(os.environ["LOCALAPPDATA"]) / "stm32cube/bundles/gnu-tools-for-stm32"
        path = next(iter(sorted(bundles.glob("*/bin/" + exe), reverse=True)), None)
    if not path or not Path(path).is_file():
        raise ValueError(f"Missing {exe}. Add the Arm GNU bin directory to PATH "
                         "or set EVO_ARM_BIN to that directory.")
    return str(path)


def compile_image(image, arguments):
    if image.suffix.lower() != ".evo":
        raise ValueError("Choose an output filename ending in .evo")
    image.parent.mkdir(parents=True, exist_ok=True)
    elf = image.with_suffix(".elf")
    subprocess.run([tool("gcc"), "-mcpu=cortex-m7", "-mthumb", "-I", ROOT / "include",
                    "-ffunction-sections", "-fdata-sections", "-nostartfiles",
                    "-Wl,--gc-sections", "-Wl,--build-id=none", "-T", ROOT / "runtime/evo.ld",
                    *arguments, "-o", elf], check=True)
    header = elf.read_bytes()[:52]
    if (header[:6] != b"\x7fELF\x01\x01" or struct.unpack_from("<H", header, 18)[0] != 40
            or struct.unpack_from("<I", header, 24)[0] != 0x24000001):
        raise ValueError(f"Invalid Cortex-M7 Thumb entry point in {elf}")
    subprocess.run([tool("objcopy"), "-O", "binary", elf, image], check=True)
    if not 2 <= image.stat().st_size <= 448 * 1024:
        raise ValueError(f"Invalid image size for {image}")
    print(f"Built {image} ({image.stat().st_size:,} bytes)")
    return image


def configure(parser):
    parser.add_argument("output", type=Path, help="path to the output .evo")
    parser.add_argument("arguments", nargs=argparse.REMAINDER,
                        help="use -- then list your GCC options, source files and libraries")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", action="version", version=VERSION)
    configure(parser)
    args = parser.parse_args()
    if not args.arguments:
        parser.error("supply your sources after the output filename")
    compile_image(args.output, args.arguments)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as err:
        sys.exit(err.returncode)
    except (OSError, ValueError) as err:
        sys.exit(f"Evo SDK: {err}")
