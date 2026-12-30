import argparse
import concurrent.futures
import re
import sys
from pathlib import Path

from play import play

ROOT = Path(__file__).resolve().parent.parent
STARTED = [r"file read init\.txt: ok", r"file read data\.csa: ok", r"Direct3D device: 00000000", r"first frame:",
           r"the game gets the left mouse button", r"window [1-9]\d*x[1-9]\d*", r"test run over, [1-9]\d* frames"]
CASES = {
    "cd without disc": ("cd", False, [r"file read init\.txt: ok", r'message box "Insert .* CD"', r"ended with code 0"]),
    "cd with disc": ("cd", True, [r"file read .*\.ico: ok", *STARTED]),
    "patched": ("patched", False, STARTED),
    "patched fullscreen": ("patched", False, [r"window: fullscreen, \d+ x \d+", *STARTED]),
    "original fullscreen": ("patched", False, [r"Direct3D device: .* fullscreen", r"gamma: a curve of the game", r"Direct3D device: 00000000", r"first frame:", r"test run over, [1-9]\d* frames"]),
}


def run(game, case, seconds, configuration):
    form, disc, expected = CASES[case]
    folder = ROOT / "build" / "smoke" / game / case.replace(" ", "-")
    folder.mkdir(parents=True, exist_ok=True)
    script = folder / "script.txt"
    script.write_text("4 click\n", encoding="utf-8")
    code, log, _ = play(game, form, folder, seconds, script=script, disc=disc, configuration=configuration,
                        fullscreen="fullscreen" in case, extra=("--original",) if "original" in case else ())
    problems = [f"not in the log: {pattern}" for pattern in expected if not re.search(pattern, log)]
    if code:
        problems.insert(0, f"exit code {code}")
    return case, ["does not stop"] if code is None else problems


def main():
    parser = argparse.ArgumentParser(description="Start a game in every form on a hidden desktop and check its log.")
    parser.add_argument("game", nargs="?", default="autumn")
    parser.add_argument("--seconds", type=int, default=6)
    parser.add_argument("--release", action="store_true")
    arguments = parser.parse_args()
    configuration = "Release" if arguments.release else "Debug"
    with concurrent.futures.ThreadPoolExecutor(len(CASES)) as pool:
        results = list(pool.map(lambda case: run(arguments.game, case, arguments.seconds, configuration), CASES))
    for case, problems in results:
        print(f"{'failed' if problems else 'ok    '} {arguments.game}, {case}")
        for problem in problems:
            print(f"         {problem}")
    print(f"logs and pictures: {ROOT / 'build' / 'smoke' / arguments.game}")
    return 1 if any(problems for _, problems in results) else 0


if __name__ == "__main__":
    sys.exit(main())
