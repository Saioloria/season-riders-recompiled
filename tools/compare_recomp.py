import argparse
import subprocess
import sys
import time
from pathlib import Path

import lift
import unpack

ROOT = Path(__file__).resolve().parent.parent
NAME = "season-riders-recomp"


def find_program():
    places = [f"build/*/{folder}{NAME}{ending}" for folder in ("Release/", "Debug/", "recomp/**/") for ending in ("", ".exe")]
    found = [path for place in places for path in ROOT.glob(place) if path.is_file()]
    if not found:
        sys.exit(f"no {NAME} in build/, build it first or name it with --program")
    return max(found, key=lambda path: path.stat().st_mtime)


def first_difference(expected, actual):
    for name in sorted({path.name for path in expected.iterdir()} | {path.name for path in actual.iterdir()}):
        paths = expected / name, actual / name
        if not all(path.exists() for path in paths):
            return f"{name} exists only in the {'Python' if paths[0].exists() else 'C'} output"
        texts = [path.read_bytes() for path in paths]
        if texts[0] == texts[1]:
            continue
        lines = [text.split(b"\n") for text in texts]
        for number, pair in enumerate(zip(*lines), 1):
            if pair[0] != pair[1]:
                return f"{name}, line {number}\n  Python: {pair[0][:300]!r}\n  C:      {pair[1][:300]!r}"
        return f"{name} is longer in the {'Python' if len(lines[0]) > len(lines[1]) else 'C'} output"
    return None


def compare(program, engine, form, arguments):
    executable = lift.find_executable(engine, form, arguments.orig, arguments.config)
    expected = lift.target_folder(arguments.gen, engine, form) / "src"
    if arguments.fresh or not expected.exists():
        reference = arguments.out / "python"
        report, error = lift.run(engine, form, arguments.orig, reference, arguments.config)
        if error:
            return f"the Python translator failed: {error}"
        expected = lift.target_folder(reference, engine, form) / "src"
    target = lift.target_folder(arguments.out / "c", engine, form)
    started = time.time()
    result = subprocess.run([str(program), "translate", "--exe", str(executable), "--config", str(arguments.config / f"{engine}.json"),
                             "--engine", engine.removeprefix("engine-"), "--form", form, "--out", str(target)],
                            capture_output=True, text=True, encoding="utf-8", errors="replace")
    seconds = time.time() - started
    if result.returncode:
        return f"the C translator failed with {result.returncode}: {result.stderr.strip()}"
    difference = first_difference(expected, target / "src")
    if not difference:
        files = [path.stat().st_size for path in expected.iterdir()]
        print(f"{engine} {form}: identical, {len(files)} files, {sum(files)} bytes, {seconds:.1f} s")
    return difference


def main():
    parser = argparse.ArgumentParser(description="Compare the translator in C with the one in Python, for every engine and form in orig/.")
    parser.add_argument("engine", nargs="?", help="only this one, for example 2007-12")
    parser.add_argument("--fresh", action="store_true", help="translate with Python again instead of taking what is in gen/")
    parser.add_argument("--program", type=Path, help=f"the {NAME} to test, default: the newest in build/")
    parser.add_argument("--orig", type=Path, default=ROOT / "orig")
    parser.add_argument("--gen", type=Path, default=ROOT / "gen")
    parser.add_argument("--config", type=Path, default=ROOT / "config")
    parser.add_argument("--out", type=Path, default=ROOT / "build" / "compare-recomp")
    arguments = parser.parse_args()
    program = (arguments.program or find_program()).resolve()
    engines, _ = unpack.load_config(arguments.config)
    wanted = "engine-" + arguments.engine.removeprefix("engine-") if arguments.engine else None
    compared, failed = 0, False
    for engine in engines:
        for form in ("cd", "patched"):
            if wanted not in (None, engine):
                continue
            try:
                difference = compare(program, engine, form, arguments)
            except lift.LiftError as error:
                print(f"{engine} {form}: skipped, {error}")
                continue
            compared += 1
            if difference:
                failed = True
                print(f"{engine} {form}: different, {difference}")
    if not compared:
        print("nothing to compare")
    return failed or not compared


if __name__ == "__main__":
    sys.exit(main())
