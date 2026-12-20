"""Build the standalone SMS example with a user-supplied ZOT core."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
SDK = HERE.parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zot", type=Path, required=True, help="folder with z80.c and z80.h")
    parser.add_argument("--out", type=Path, default=SDK / "build/Sonic")
    args = parser.parse_args()
    core = args.zot.resolve()
    if not all((core / name).is_file() for name in ("z80.c", "z80.h")):
        parser.error("Set --zot to the directory containing z80.c and z80.h")
    output = args.out.resolve() / "Sonic The Hedgehog.evo"
    flags = ["-std=gnu11", "-O2", "-Wall", "-Wextra", "-fno-strict-aliasing",
             "-mfpu=fpv5-d16", "-mfloat-abi=hard", '-DZ80_HOT_SECTION=".text.z80"',
             "-I", core, "-Xlinker", "-Map", "-Xlinker", output.with_suffix(".map")]
    if re.search(r"\buint64_t\s+io_clock\s*;", (core / "z80.h").read_text(encoding="utf-8")):
        flags.append("-DSMS_HAS_IO_CLOCK")
    sources = ["evo_main.c", "sms.c", "video.c", "pacing.c", core / "z80.c"]
    subprocess.run([sys.executable, SDK / "native.py", output, "--", *flags, *sources],
                   cwd=HERE, check=True)
    if (core / "LICENSE").is_file():
        shutil.copyfile(core / "LICENSE", output.parent / "ZOT-LICENSE.txt")


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except OSError as error:
        sys.exit(str(error))
