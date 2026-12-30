"""Build a bare-metal EvoSD game using Python 3.9+ and Arm GNU Toolchain."""
import argparse
import os
import re
import shutil
import subprocess
import sys

from native import ROOT, VERSION, compile_image, compile_native, configure, tool

EXAMPLES = ("HelloEvo", "StarCatch", "GlowGrid", "LCDMeter", "LCDCanvas", "FujiNet", "FlashDemo",
            "InputMonitor", "MouseTest", "GamepadTest", "USBDetective", "LaunchTest", "LaunchChild",
            "RomLaunch")
NATIVE_EXAMPLES = ("Sonic",)
COMMON = ["-std=c11", "-Wall", "-Wextra", ROOT / "runtime/evo.c"]


def project(name):
    if (not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]{0,39}", name) or
            re.fullmatch(r"(?i:all|con|prn|aux|nul|com[0-9]|lpt[0-9])", name)):
        raise ValueError("Use 1-40 letters, digits or underscores. Start with a letter "
                         "and avoid reserved names.")
    return ROOT / ("examples" if name in EXAMPLES + NATIVE_EXAMPLES else "projects") / name


def sources(name):
    if name in NATIVE_EXAMPLES:
        raise ValueError(f"{name} uses native I/O outside the desktop preview. See examples/{name}/README.md")
    folder = project(name)
    files = sorted(folder.glob("*.c"))
    if not files:
        raise ValueError(f"No C files in {folder}. Try: python evo.py new {name}")
    return files


def build(name):
    src = sources(name)
    from tools.flash import project_options
    filename = "USB Detective.evo" if name == "USBDetective" else name + ".evo"
    return compile_image(ROOT / "build" / name / filename,
                         [*COMMON, "-Os", "-ffreestanding", "-nostdlib",
                          ROOT / "runtime/start.c", ROOT / "runtime/memory.c", *src, "-lgcc"],
                         **project_options(project(name)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", action="version", version=VERSION)
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("doctor", help="check the Arm toolchain")
    sub.add_parser("test", help="run the example tests with a native C compiler")
    native = sub.add_parser("native", help="link your own _start directly against the Evo API")
    configure(native)
    builder = sub.add_parser("build", help="compile NAME or use all for the self-contained examples")
    builder.add_argument("name")
    builder.add_argument("options", nargs=argparse.REMAINDER, help="native example build options")
    new = sub.add_parser("new", help="create a project in projects/NAME")
    new.add_argument("name")
    new.add_argument("--flash", action="store_true", help="start with the Bank 2 example")
    for command, help_text in (("run", "upload and launch a project or file, replacing the SD target automatically"),
                               ("upload", "send a project or file to SD"),
                               ("launch", "start a project or absolute SD path already on SD")):
        deploy = sub.add_parser(command, help=help_text, description=help_text)
        deploy.add_argument("target", help="project names build first for run and upload")
        deploy.add_argument("--ip", default=os.getenv("EVOSD_IP"), help="EvoSD IPv4 address (or EVOSD_IP)")
        if command != "launch":
            deploy.add_argument("--dest", help="absolute SD filename, including extension")
            # Accept the old run --replace spelling for existing scripts.
            deploy.add_argument("--replace", action="store_true", default=command == "run",
                                help="allow replacing an existing file" if command == "upload" else argparse.SUPPRESS)
    preview_cmd = sub.add_parser("preview", help="play a trusted project on this computer")
    preview_cmd.add_argument("name")
    preview_cmd.add_argument("--lcd", choices=("on", "basic", "off"), default="on",
                             help="simulate full LCD support, no stripe extension, or no LCD")
    preview_cmd.add_argument("--launch", choices=("file", "ram", "direct"),
                             help="simulate a selected filename, a preloaded ROM, or a standalone .evo")
    args = parser.parse_args()
    if args.command == "doctor":
        for name in ("gcc", "objcopy"):
            exe = tool(name)
            print(exe, subprocess.check_output([exe, "--version"], text=True).splitlines()[0])
    elif args.command == "new":
        folder = project(args.name)
        if folder.exists() or args.name.lower() in [n.lower() for n in EXAMPLES + NATIVE_EXAMPLES]:
            raise ValueError("That project or example name is already taken.")
        folder.mkdir(parents=True)
        template = project("FlashDemo" if args.flash else "HelloEvo")
        shutil.copyfile(template / "main.c", folder / "main.c")
        if args.flash:
            shutil.copyfile(template / "flash.json", folder / "flash.json")
        print(f"Edit {folder / 'main.c'}\nBuild with: python evo.py build {args.name}")
    elif args.command in ("run", "upload", "launch"):
        from tools.deploy import deploy
        if not args.ip:
            parser.error("supply --ip or set EVOSD_IP")
        deploy(args, build, project)
    elif args.command == "native":
        if not args.arguments:
            native.error("supply your sources after the output filename")
        compile_native(args)
    elif args.command == "build":
        if args.name in NATIVE_EXAMPLES:
            result = subprocess.run([sys.executable, project(args.name) / "build.py", *args.options])
            sys.exit(result.returncode)
        if args.options:
            builder.error("extra options are only supported by native examples")
        for name in EXAMPLES if args.name == "all" else [args.name]:
            build(name)
    else:
        from tools import preview
        if args.command == "preview":
            preview.play(args.name, args.lcd, args.launch)
        else:
            from tools import checks
            checks.run()


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, subprocess.CalledProcessError, ImportError) as err:
        sys.exit(f"Evo SDK: {err}")
