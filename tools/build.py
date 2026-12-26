import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VSWHERE = Path(os.environ.get("ProgramFiles(x86)", "C:/Program Files (x86)")) / \
    "Microsoft Visual Studio/Installer/vswhere.exe"


def find_cmake():
    found = shutil.which("cmake")
    if found:
        return Path(found)
    if VSWHERE.exists():
        output = subprocess.run([str(VSWHERE), "-latest", "-products", "*", "-find", "**/CMake/bin/cmake.exe"],
                                capture_output=True, text=True, check=True).stdout.splitlines()
        if output:
            return Path(output[0])
    sys.exit("no CMake found, install the Visual Studio Build Tools with C++")


def main():
    parser = argparse.ArgumentParser(description="Configure, build, test and start the program, or delete build/ except build/deps/.")
    parser.add_argument("action", choices=("build", "test", "run", "clean"))
    parser.add_argument("--release", action="store_true")
    parser.add_argument("--game", default="autumn")
    parser.add_argument("--engine", default="2007-12")
    parser.add_argument("--form", choices=("cd", "patched"), default="patched")
    arguments = parser.parse_args()
    if arguments.action == "clean":
        for path in (ROOT / "build").glob("*"):
            if path.name != "deps":
                shutil.rmtree(path) if path.is_dir() else path.unlink()
        return 0
    preset = "release" if arguments.release else "debug"
    cmake = find_cmake()
    name = f"season-riders-{arguments.engine}" + ("-patched" if arguments.form == "patched" else "")
    commands = [[cmake, "--preset", "x86"], [cmake, "--build", "--preset", preset]]
    if arguments.action == "test":
        commands.append([cmake.with_name("ctest" + cmake.suffix), "--preset", preset])
    if arguments.action == "run":
        commands.append([ROOT / "build" / "x86" / preset.capitalize() / f"{name}.exe", "--game",
                         ROOT / "orig" / arguments.game, "--user", ROOT / "build" / "user", "--windowed"])
    for command in commands:
        code = subprocess.run([str(part) for part in command], cwd=ROOT).returncode
        if code:
            return code
    return 0


if __name__ == "__main__":
    sys.exit(main())
