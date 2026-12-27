"""Make saved games at different points of the story, with the horse at another place each time.

python tools/story.py                     make all that are missing, one after the other
python tools/story.py --only lighthouse   make this one, even if it is there
python tools/play.py SCRIPT --load --saves build/story/lighthouse ...
"""
import argparse
import re
import shutil
import sys
from pathlib import Path

import play

FOLDER = play.ROOT / "build" / "story"
SCRIPTS = play.ROOT / "tests" / "scripts"
QUEST = re.compile(r"E1_Quest_(L\d\d_\d\d\d)\.SetQuestState\((\d)\)")
PLACES = {
    "hillcrest": ("L02", "Hillcrest"),
    "valdale": ("L04", "Valdale"),
    "lighthouse": ("L06", "LightHouse1"),
    "marsh": ("L08", "MarshLakeIsland"),
    "firgrove": ("L10", "Firgrove"),
    "end": ("L11", "JorvikStable"),
}


def script_for(chapter, place):
    lines, last = ["10 move 390 300"], 21.0
    for line in (SCRIPTS / "finish-game.txt").read_text(encoding="utf-8").splitlines():
        found = QUEST.search(line)
        if not found or found[1][:3] == "L00" or found[1][:3] > chapter:
            continue
        last = float(line.split()[0])
        lines.append(line)
        if found[1][:3] == chapter and found[2] == "2":
            break
    lines += [f'{last + 2:.1f} script global/Horse.SetOrientationByObject("global/WarpPoints/{place}");',
              f"{last + 7:.1f} shot place", f"{last + 8:.1f} script /Mission.SaveHack();", f"{last + 11:.1f} shot saved"]
    return "\n".join(lines) + "\n", int(last + 13)


def make(name, before):
    chapter, place = PLACES[name]
    folder = FOLDER / "runs" / name
    folder.mkdir(parents=True, exist_ok=True)
    text, seconds = script_for(chapter, place)
    script = folder / "script.txt"
    script.write_text(text, encoding="utf-8")
    code, _, _ = play.play("autumn", "patched", folder, seconds, script, configuration="Release",
                           extra=["--load", "--ride"], saves=before)
    old = {path.name: path.stat().st_size for path in before.glob("*/SaveGame/*.sav")}
    saved = [path for path in folder.glob("user/*/SaveGame/*.sav") if path.stat().st_size != old.get(path.name)]
    if code or not saved:
        sys.exit(f"{name}: exit code {code}, nothing new was saved, log in {folder / 'log.txt'}")
    shutil.rmtree(FOLDER / name, ignore_errors=True)
    shutil.copytree(folder / "user", FOLDER / name, ignore=shutil.ignore_patterns("controls.ini"))
    print(f"{name}: chapter {chapter} begun, at {place}, {seconds} seconds", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--from", dest="base", type=Path, default=play.ROOT / "build" / "handover" / "riding",
                        help="folder with a saved game in which the horse can be ridden")
    parser.add_argument("--only", choices=PLACES)
    arguments = parser.parse_args()
    for name in [arguments.only] if arguments.only else [n for n in PLACES if not (FOLDER / n).exists()]:
        make(name, arguments.base)
    return 0


if __name__ == "__main__":
    sys.exit(main())
