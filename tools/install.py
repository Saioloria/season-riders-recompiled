"""Read a disc, translate its engine and build the program, for the launcher.

python tools/install.py SOURCE        SOURCE is a ZIP, an ISO, a CD drive or a folder
python tools/install.py --again GAME  builds a game that is there once more, for a new version of the program

In the project it builds one program per engine with CMake. In the package for players, or with --host, it compiles the code with the Clang
that lies there into a library for season-riders-game.exe.

Prints "step NAME PART" while it works, "game NAME" when it knows the disc, and at the end "done playable", "done read" or
"error REASON DETAIL". A line on the standard input, or its end, stops everything.
"""
import _thread
import argparse
import ctypes
import hashlib
import math
import msvcrt
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import zipfile
from pathlib import Path

import build
import compile as player
import toolkit
import unpack

ROOT = Path(__file__).resolve().parent.parent
SPACE = 2 << 30
BROKEN_PIPE = 109
SECONDS_BETWEEN = 0.25
WRITTEN_FOR_ZIP = 3.4
WRITTEN_FOR_ISO = 2.4
WRITTEN_FOR_CABINETS = 1.8
TRANSLATING = 40
TRANSLATED = "translated.key"
REASONS = (
    ("unknown", ("unknown ", "belongs to")),
    ("nothing", ("no ISO", "no installer", "expected a ZIP", "expected PXStudio", "no PXStudio", "is missing next to")),
)


class Failure(Exception):
    def __init__(self, reason, detail=""):
        super().__init__(detail)
        self.reason = reason


class Report:
    def __init__(self, out):
        self.out = out
        self.child = None

    def line(self, text):
        self.out.write(text + "\n")
        self.out.flush()

    def step(self, name, part):
        self.line(f"step {name} {min(max(part, 0), 1):.3f}")


def folder_size(folders):
    size = 0
    for folder in folders:
        for directory, _, names in os.walk(folder):
            for name in names:
                try:
                    size += os.path.getsize(os.path.join(directory, name))
                except OSError:
                    continue
    return size


class Watch:
    def __init__(self, report, name, measure):
        self.report, self.name, self.measure = report, name, measure
        self.over = threading.Event()
        self.thread = threading.Thread(target=self.run, daemon=True)

    def run(self):
        highest = 0
        while not self.over.wait(SECONDS_BETWEEN):
            highest = max(highest, min(self.measure(), 0.98))
            self.report.step(self.name, highest)

    def __enter__(self):
        self.report.step(self.name, 0)
        self.thread.start()

    def __exit__(self, kind, error, trace):
        self.over.set()
        self.thread.join()
        if not kind:
            self.report.step(self.name, 1)


def expected_size(source):
    if source.is_file():
        return source.stat().st_size * (WRITTEN_FOR_ZIP if source.suffix.lower() == ".zip" else WRITTEN_FOR_ISO)
    images = [path for path in source.rglob("*") if path.is_file() and path.suffix.lower() == ".iso"]
    if images:
        return images[0].stat().st_size * WRITTEN_FOR_ISO
    return sum(path.stat().st_size for path in source.rglob("data*.cab")) * WRITTEN_FOR_CABINETS


def reason_of(error):
    text = str(error)
    return next((reason for reason, parts in REASONS if any(part in text for part in parts)), "broken")


def read(source, orig, config, report):
    if not source.exists():
        raise Failure("nothing")
    orig.mkdir(parents=True, exist_ok=True)
    if shutil.disk_usage(orig).free < SPACE:
        raise Failure("space")
    try:
        expected = max(expected_size(source), 1)
        with Watch(report, "read", lambda: folder_size(orig.glob(".unpack-*")) / expected):
            return unpack.unpack(source, orig, config, force=True)
    except unpack.UnpackError as error:
        raise Failure(reason_of(error), str(error)) from error
    except (OSError, EOFError, ValueError, zipfile.BadZipFile) as error:
        raise Failure("broken", str(error)) from error


def run(command, report, name, on_line=None):
    report.child = subprocess.Popen([str(part) for part in command], cwd=ROOT, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True, errors="replace", creationflags=subprocess.CREATE_NO_WINDOW)
    last = []
    for line in report.child.stdout:
        last = [*last[-20:], line.rstrip()]
        if on_line:
            on_line(line)
    if report.child.wait():
        for line in last:
            report.line(line)
        raise Failure(name)
    report.child = None


def translator_key(engine, config):
    digest = hashlib.sha256((toolkit.folder() / toolkit.STAMP).read_bytes())
    for path in (ROOT / "tools" / "lift.py", config / f"engine-{engine}.json"):
        digest.update(path.read_bytes().replace(b"\r\n", b"\n"))
    return digest.hexdigest()


def is_translated(folder, key):
    stamp = folder / TRANSLATED
    return (folder / "src" / "engine_info.c").is_file() and stamp.is_file() and stamp.read_text() == key


def translate(engine, forms, orig, gen, config, report):
    key = translator_key(engine, config)
    wanted = [form for form in forms if not is_translated(gen / build.program_folder(engine, form), key)]
    started = time.monotonic()
    for number, form in enumerate(wanted):
        with Watch(report, "translate", lambda done=number: (done + 1 - math.exp((started - time.monotonic()) / TRANSLATING)) / len(wanted)):
            run([sys.executable, "-B", ROOT / "tools" / "lift.py", engine, "--form", form, "--orig", orig, "--gen", gen, "--config", config], report, "translate")
        (gen / build.program_folder(engine, form) / TRANSLATED).write_text(key)
    report.step("translate", 1)


def build_program(engine, forms, gen, report):
    names = [build.program_name(engine, form) for form in forms]
    total = sum(len(list((gen / build.program_folder(engine, form) / "src").glob("*.c"))) for form in forms)
    compiled = []

    def count(line):
        if re.fullmatch(r"\s*\w+\.c\s*", line):
            compiled.append(line)
            report.step("build", 0.95 * len(compiled) / max(total, len(compiled)))

    report.step("build", 0)
    cmake = build.find_cmake()
    run([cmake, "--preset", "x86"], report, "build")
    run([cmake, "--build", "--preset", "release", "--target", *names], report, "build", count)
    report.step("build", 1)


def build_library(engine, form, gen, host, compiler, report):
    if not player.is_current(gen / build.program_folder(engine, form), host):
        def follow(line):
            if line.startswith("part "):
                report.step("build", float(line[5:]))

        report.step("build", 0)
        run([sys.executable, "-B", ROOT / "tools" / "compile.py", engine, "--form", form, "--gen", gen, "--host", host, "--compiler", compiler],
            report, "build", follow)
    report.step("build", 1)


def look_again(game, orig, config, report):
    try:
        result = unpack.check_game(orig / game, *unpack.load_config(config))
    except (unpack.UnpackError, OSError) as error:
        raise Failure("broken", str(error)) from error
    report.step("read", 1)
    return result


def install(source, orig, gen, config, report, again=None, host=None, compiler=None):
    result = look_again(again, orig, config, report) if again else read(source, orig, config, report)
    report.line(f"game {result['game']}")
    engine = result["engine"].removeprefix("engine-")
    engines, _ = unpack.load_config(config)
    if not engines[result["engine"]].get("addresses"):
        return False
    forms = result["forms"]
    if host:
        forms = [build.PREFERRED if build.PREFERRED in forms else forms[0]]
    translate(engine, forms, orig, gen, config, report)
    if host:
        build_library(engine, forms[0], gen, host, compiler, report)
    else:
        build_program(engine, forms, gen, report)
    return True


def wait_for_stop():
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    pipe = ctypes.c_void_p(msvcrt.get_osfhandle(sys.stdin.fileno()))
    waiting = ctypes.c_ulong(0)
    while kernel.PeekNamedPipe(pipe, None, 0, None, ctypes.byref(waiting), None):
        if waiting.value:
            return True
        time.sleep(SECONDS_BETWEEN)
    return ctypes.get_last_error() == BROKEN_PIPE


def stop_on_input(report):
    if not wait_for_stop():
        return
    if report.child:
        subprocess.run(["taskkill", "/T", "/F", "/PID", str(report.child.pid)], capture_output=True,
                       creationflags=subprocess.CREATE_NO_WINDOW)
    _thread.interrupt_main()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("source", type=Path, nargs="?")
    parser.add_argument("--again", metavar="GAME")
    parser.add_argument("--orig", type=Path, default=ROOT / "orig")
    parser.add_argument("--gen", type=Path, default=ROOT / "gen")
    parser.add_argument("--config", type=Path, default=ROOT / "config")
    parser.add_argument("--host", type=Path, default=player.default_host() if toolkit.is_packaged() else None)
    parser.add_argument("--compiler", type=Path, default=player.default_compiler())
    arguments = parser.parse_args()
    if bool(arguments.source) == bool(arguments.again):
        parser.error("one of SOURCE and --again is needed")
    report = Report(sys.stdout)
    threading.Thread(target=stop_on_input, args=(report,), daemon=True).start()
    try:
        playable = install(arguments.source, arguments.orig, arguments.gen, arguments.config, report, arguments.again,
                           arguments.host, arguments.compiler)
        report.line(f"done {'playable' if playable else 'read'}")
        return 0
    except Failure as failure:
        report.line(f"error {failure.reason} {failure}")
    except KeyboardInterrupt:
        report.line("error stopped")
    return 1


if __name__ == "__main__":
    code = main()
    sys.stdout.flush()
    os._exit(code)
