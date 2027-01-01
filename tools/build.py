import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

import box
import player_tools

ROOT = Path(__file__).resolve().parent.parent
VSWHERE = Path(os.environ.get("ProgramFiles(x86)", "C:/Program Files (x86)")) / \
    "Microsoft Visual Studio/Installer/vswhere.exe"


def use_own_tools():
    os.environ["PATH"] = os.pathsep.join(filter(None, (os.environ.get("PATH"), str(Path(sys.executable).parent))))


def find_cmake():
    found = shutil.which("cmake")
    if found:
        return Path(found)
    if VSWHERE.exists():
        output = subprocess.run([str(VSWHERE), "-latest", "-products", "*", "-find", "**/CMake/bin/cmake.exe"],
                                capture_output=True, text=True, check=True).stdout.splitlines()
        if output:
            return Path(output[0])
    sys.exit("no CMake found, install the Visual Studio Build Tools with C++" if os.name == "nt" else "no CMake found, run: make setup")


def find_ninja(cmake):
    """Ninja comes with Visual Studio next to CMake, if it is not in the PATH."""
    beside = cmake.parent.parent.parent / "Ninja"
    if not shutil.which("ninja") and beside.is_dir():
        os.environ["PATH"] = str(beside) + os.pathsep + os.environ["PATH"]


def program_folder(engine, form):
    return engine + ("-patched" if form == "patched" else "")


def program_name(engine, form):
    return "season-riders-" + program_folder(engine, form)


def main():
    parser = argparse.ArgumentParser(description="Configure, build, test and start the program, or delete build/ except build/deps/.")
    parser.add_argument("action", choices=("build", "test", "run", "launcher", "clean"))
    parser.add_argument("--release", action="store_true")
    parser.add_argument("--game", default="autumn")
    parser.add_argument("--engine", default="2007-12")
    parser.add_argument("--form", choices=("cd", "patched"), default="patched")
    parser.add_argument("--jobs", type=int, help="how many files are compiled at once")
    parser.add_argument("--box", action="store_true", help="on Linux, build in a container even if every tool is installed")
    parser.add_argument("-D", dest="define", action="append", default=[], metavar="NAME=VALUE", help="a setting for CMake")
    arguments = parser.parse_args()
    if arguments.action == "clean":
        for path in (ROOT / "build").glob("*"):
            if path.name != "deps":
                shutil.rmtree(path) if path.is_dir() else path.unlink()
        return 0
    use_own_tools()
    system = "windows" if os.name == "nt" else "unix"
    kind = "release" if arguments.release else "debug"
    preset = f"{system}-{kind}"
    folder, ending = ROOT / "build" / "x64" / kind.capitalize(), ".exe" if os.name == "nt" else ""
    prefix = box.prefix() if box.is_wanted(arguments.box) else []
    cmake = Path("cmake") if prefix else find_cmake()
    if os.name == "nt":
        player_tools.build_compiler()
        find_ninja(cmake)
    name = program_name(arguments.engine, arguments.form)
    jobs = ["--parallel", arguments.jobs] if arguments.jobs else []
    commands = [[*prefix, cmake, "--preset", system, *(f"-D{setting}" for setting in arguments.define)], [*prefix, cmake, "--build", "--preset", preset, *jobs]]
    if arguments.action == "test":
        commands.append([*prefix, cmake.with_name("ctest" + cmake.suffix), "--preset", preset])
    if arguments.action == "run":
        commands.append([folder / f"{name}{ending}", "--game",
                         ROOT / "orig" / arguments.game, "--user", ROOT / "build" / "user", "--windowed"])
    if arguments.action == "launcher":
        commands.append([folder / f"season-riders-launcher{ending}"])
    for command in commands:
        code = subprocess.run([str(part) for part in command], cwd=ROOT).returncode
        if code:
            return code
    return 0


if __name__ == "__main__":
    sys.exit(main())
