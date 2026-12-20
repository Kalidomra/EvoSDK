"""Build a bare-metal EvoSD game using Python 3.9+ and Arm GNU Toolchain."""
import argparse
import re
import shutil
import subprocess
import sys

from native import ROOT, VERSION, compile_image, configure, tool

EXAMPLES = ("HelloEvo", "StarCatch", "GlowGrid")
COMMON = ["-std=c11", "-Wall", "-Wextra", ROOT / "runtime/evo.c"]


def project(name):
    if (not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]{0,39}", name) or
            re.fullmatch(r"(?i:all|con|prn|aux|nul|com[0-9]|lpt[0-9])", name)):
        raise ValueError("Use 1-40 letters, digits or underscores. Start with a letter "
                         "and avoid reserved names.")
    return ROOT / ("examples" if name in EXAMPLES else "projects") / name


def sources(name):
    folder = project(name)
    files = sorted(folder.glob("*.c"))
    if not files:
        raise ValueError(f"No C files in {folder}. Try: python evo.py new {name}")
    return files


def build(name):
    src = sources(name)
    return compile_image(ROOT / "build" / name / (name + ".evo"),
                         [*COMMON, "-Os", "-ffreestanding", "-nostdlib",
                          ROOT / "runtime/start.c", ROOT / "runtime/memory.c", *src, "-lgcc"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", action="version", version=VERSION)
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("doctor", help="check the Arm toolchain")
    sub.add_parser("test", help="run the example tests with a native C compiler")
    native = sub.add_parser("native", help="link your own _start directly against the Evo API")
    configure(native)
    for cmd, help_text in (("new", "copy HelloEvo to projects/NAME"),
                           ("preview", "play a trusted project on this computer"),
                           ("build", "compile NAME or use all for the three examples")):
        sub.add_parser(cmd, help=help_text).add_argument("name")
    args = parser.parse_args()
    if args.command == "doctor":
        for name in ("gcc", "objcopy"):
            exe = tool(name)
            print(exe, subprocess.check_output([exe, "--version"], text=True).splitlines()[0])
    elif args.command == "new":
        folder = project(args.name)
        if folder.exists() or args.name.lower() in [n.lower() for n in EXAMPLES]:
            raise ValueError("That project or example name is already taken.")
        folder.mkdir(parents=True)
        shutil.copyfile(project("HelloEvo") / "main.c", folder / "main.c")
        print(f"Edit {folder / 'main.c'}\nBuild with: python evo.py build {args.name}")
    elif args.command == "native":
        if not args.arguments:
            native.error("supply your sources after the output filename")
        compile_image(args.output, args.arguments)
    elif args.command == "build":
        for name in EXAMPLES if args.name == "all" else [args.name]:
            build(name)
    else:
        from tools import preview
        if args.command == "preview":
            preview.play(args.name)
        else:
            from tools import checks
            checks.run()


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, subprocess.CalledProcessError, ImportError) as err:
        sys.exit(f"Evo SDK: {err}")
