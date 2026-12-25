import argparse
import concurrent.futures
import re
import shutil
import subprocess
import sys
from pathlib import Path

import unpack

ROOT = Path(__file__).resolve().parent.parent
STARTED = [r"file read init\.txt: ok", r"file read data\.csa: ok", r"Direct3D device: 00000000", r"first frame:",
           r'window "Star Stable \d"', r"test run over, [1-9]"]
CASES = {
    "cd without disc": ("cd", False, [r"file read init\.txt: ok", r'message box "Insert .* CD"', r"ended with code 0"]),
    "cd with disc": ("cd", True, [r"file read R:\\.*\.ico: ok", *STARTED]),
    "patched": ("patched", False, STARTED),
}


def run(game, engine, case, seconds, configuration):
    form, disc, expected = CASES[case]
    folder = ROOT / "build" / "smoke" / game / case.replace(" ", "-")
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    name = f"season-riders-{engine}" + ("-patched" if form == "patched" else "")
    source = ROOT / "orig" / game
    command = [ROOT / "build" / "x86" / configuration / f"{name}.exe", "--game", source, "--user", folder / "user",
               "--seconds", seconds, "--windowed", "--log", folder / "log.txt", "--shot", folder / "shot.bmp"]
    if disc:
        command += ["--disc", source]
    try:
        code = subprocess.run([str(part) for part in command], capture_output=True, timeout=seconds + 60).returncode
    except subprocess.TimeoutExpired:
        return case, ["does not stop"]
    log = (folder / "log.txt").read_text(encoding="utf-8", errors="replace") if (folder / "log.txt").exists() else ""
    problems = [f"not in the log: {pattern}" for pattern in expected if not re.search(pattern, log)]
    if code:
        problems.insert(0, f"exit code {code}")
    return case, problems


def main():
    parser = argparse.ArgumentParser(description="Start a game in every form on a hidden desktop and check its log.")
    parser.add_argument("game", nargs="?", default="autumn")
    parser.add_argument("--seconds", type=int, default=6)
    parser.add_argument("--release", action="store_true")
    arguments = parser.parse_args()
    _, games = unpack.load_config(ROOT / "config")
    engine = games[arguments.game]["engine"].removeprefix("engine-")
    configuration = "Release" if arguments.release else "Debug"
    with concurrent.futures.ThreadPoolExecutor(len(CASES)) as pool:
        results = list(pool.map(lambda case: run(arguments.game, engine, case, arguments.seconds, configuration), CASES))
    for case, problems in results:
        print(f"{'failed' if problems else 'ok    '} {arguments.game}, {case}")
        for problem in problems:
            print(f"         {problem}")
    print(f"logs and pictures: {ROOT / 'build' / 'smoke' / arguments.game}")
    return 1 if any(problems for _, problems in results) else 0


if __name__ == "__main__":
    sys.exit(main())
