"""Compile the made-up program of the tests with the compiler of a package and load it, without any other compiler in reach.

python tools/try_compiler.py PACKAGE [--build FOLDER]

PACKAGE is a folder with the unpacked package somewhere in it. This is the only way to try a package where no game is: the program that runs the games has to accept the code. Run the tests before, they write the program.
"""
import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MADE_UP = Path("recomp") / "files-recomp" / "\u00e4rger" / "hooks" / "src"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("package", type=Path)
    parser.add_argument("--build", type=Path, default=ROOT / "build" / "x64")
    options = parser.parse_args()
    ending = ".exe" if os.name == "nt" else ""
    work = (options.build / "try-compiler").resolve()
    shutil.rmtree(work, ignore_errors=True)
    shutil.copytree(options.build / MADE_UP, work / "src")
    recomp = next(options.package.resolve().rglob(f"season-riders-recomp{ending}"))
    game = recomp.with_name(f"season-riders-game{ending}")
    alone = {name: value for name, value in os.environ.items() if name.upper() in ("SYSTEMROOT", "TEMP", "TMP", "TMPDIR", "HOME")}
    subprocess.run([str(recomp), "compile", str(work), "--host", str(game)], env=alone, check=True, timeout=300)
    code = work / ("code.dll" if os.name == "nt" else "code.so")
    answer = subprocess.run([str(game), "--code", str(code), "--version", "--seconds", "1"], env=alone, capture_output=True, text=True, timeout=60)
    print(answer.stdout + answer.stderr, end="")
    if answer.returncode or "(test, cd)" not in answer.stdout:
        sys.exit(f"the program does not take {code}: {answer.returncode}")
    print(f"{code}: compiled by the package alone, {code.stat().st_size} bytes, and the program takes it")
    return 0


if __name__ == "__main__":
    sys.exit(main())
