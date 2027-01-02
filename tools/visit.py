"""Open the game in a visible window for the owner to try something.

python tools/visit.py --load                   load the first saved game of the last visit by itself
python tools/visit.py --load --ride            and sit on the horse, F9 does it again
python tools/visit.py --fullscreen             fill the screen, Alt and Enter change to a window
python tools/visit.py --fresh --saves FOLDER   start again with a copy of these saved games
"""
import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

import play

FOLDER = play.ROOT / "build" / "visit"


def prepare_user(saves, fresh):
    user = FOLDER / "user"
    if fresh and user.exists():
        shutil.rmtree(user)
    if saves and not user.exists():
        shutil.copytree(saves, user, ignore=shutil.ignore_patterns("controls.ini"))
    user.mkdir(parents=True, exist_ok=True)
    keys = play.ROOT / "build" / "user" / "controls.ini"
    if keys.exists() and not (user / "controls.ini").exists():
        shutil.copy2(keys, user)
    return user


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--game", default="autumn")
    parser.add_argument("--form", choices=("cd", "patched"), default="patched")
    parser.add_argument("--load", action="store_true")
    parser.add_argument("--ride", action="store_true")
    parser.add_argument("--original", action="store_true")
    parser.add_argument("--fullscreen", action="store_true")
    parser.add_argument("--watch", action="store_true", help="write camera, sticks and touchpads of every picture to watch.csv")
    parser.add_argument("--fresh", action="store_true", help="throw away the saved games of the last visit")
    parser.add_argument("--saves", type=Path, help="folder with saved games to start with")
    arguments = parser.parse_args()
    FOLDER.mkdir(parents=True, exist_ok=True)
    source = play.program(arguments.game, arguments.form, "Release")[0]
    if not source.exists():
        sys.exit(f"{source} is missing, run make build RELEASE=1 first")
    program = shutil.copy2(source, FOLDER)
    log = FOLDER / "log.txt"
    command = [program, "--game", play.ROOT / "orig" / arguments.game, "--user",
               prepare_user(arguments.saves, arguments.fresh), "--log", log]
    command += [] if arguments.fullscreen else ["--windowed"]
    command += [f"--{name}" for name in ("load", "ride", "original") if getattr(arguments, name)]
    command += ["--watch", FOLDER / "watch.csv"] if arguments.watch else []
    environment = {name: value for name, value in os.environ.items() if not name.startswith("SDL_")}
    print("the game is open", flush=True)
    code = subprocess.run([str(part) for part in command], env=environment).returncode
    print(log.read_text(encoding="utf-8", errors="replace")[-3000:])
    print(f"exit code {code}, log in {log}")
    return code


if __name__ == "__main__":
    sys.exit(main())
