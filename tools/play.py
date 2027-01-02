import argparse
import array
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import wave
import zlib
from pathlib import Path

import screen
import unpack

ROOT = Path(__file__).resolve().parent.parent
PROGRAM, CODE = (".exe", "code.dll") if os.name == "nt" else ("", "code.so")


def program(game, form, configuration):
    _, games = unpack.load_config(ROOT / "config")
    engine = games[game]["engine"].removeprefix("engine-")
    folder = ROOT / "build" / os.environ.get("SR_BUILD", "x64") / configuration
    name = engine + ("-patched" if form == "patched" else "")
    if os.environ.get("SR_PLAYER"):
        return [folder / f"season-riders-game{PROGRAM}", "--code", ROOT / "gen" / name / CODE]
    return [folder / f"season-riders-{name}{PROGRAM}"]


def convert_picture(path):
    data = path.read_bytes()
    width, height = struct.unpack_from("<ii", data, 18)
    offset = struct.unpack_from("<I", data, 10)[0]
    rows = bytearray()
    for y in range(-height):
        row = data[offset + y * width * 4:offset + (y + 1) * width * 4]
        pixels = bytearray(width * 3)
        pixels[0::3], pixels[1::3], pixels[2::3] = row[2::4], row[1::4], row[0::4]
        rows += b"\0" + pixels

    def chunk(kind, content):
        return struct.pack(">I", len(content)) + kind + content + struct.pack(">I", zlib.crc32(kind + content))

    target = path.with_suffix(".png")
    target.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, -height, 8, 2, 0, 0, 0))
                       + chunk(b"IDAT", zlib.compress(bytes(rows), 6)) + chunk(b"IEND", b""))
    path.unlink()
    return target


def convert_sound(path, log):
    found = re.search(r"SDL plays the sound: \w+, (\d+) channels, (\d+) Hz", log)
    if not found or not path.exists():
        return
    samples = array.array("f", path.read_bytes())
    with wave.open(str(path.with_suffix(".wav")), "wb") as out:
        out.setnchannels(int(found[1]))
        out.setsampwidth(2)
        out.setframerate(int(found[2]))
        out.writeframes(array.array("h", (int(max(-1.0, min(1.0, value)) * 32767) for value in samples)).tobytes())
    path.unlink()


def room_for(size):
    wanted = tuple(map(int, size.split("x"))) if size else screen.DEFAULT_SIZE
    return tuple(map(max, wanted, screen.DEFAULT_SIZE))


def own_copy(source, language, mods):
    if not language and not mods:
        return source
    (ROOT / "build" / "play").mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix=f"{source.name}-{language or 'mods'}-", dir=ROOT / "build" / "play"))
    for path in source.rglob("*"):
        target = folder / path.relative_to(source)
        if path.is_dir():
            target.mkdir(parents=True, exist_ok=True)
        elif not language or path.parent != source / "Data":
            target.parent.mkdir(parents=True, exist_ok=True)
            os.link(path, target)
    if language:
        shutil.copytree(source / "languages" / language, folder / "Data", dirs_exist_ok=True)
    if mods:
        shutil.copytree(mods, folder / "mods", dirs_exist_ok=True)
    return folder


def filmed(script):
    return sum(float(line.split()[2]) for line in script.read_text().splitlines() if line.split()[1:2] == ["film"]) if script else 0


def play(game, form, folder, seconds, script=None, disc=False, configuration="Debug", keep_user=False, extra=(),
         saves=None, fullscreen=False, language=None, settings=(), display=None, rate=60, room=None, scale=None, hand=None, panel=None, mods=None):
    folder.mkdir(parents=True, exist_ok=True)
    for old in ("shots", *(() if keep_user else ("user",))):
        shutil.rmtree(folder / old, ignore_errors=True)
    if saves:
        shutil.copytree(saves, folder / "user", ignore=shutil.ignore_patterns("controls.ini"))
    if settings:
        lines = [line.replace("=", " = ", 1) for line in ("controls_chosen=yes", *settings)]
        (folder / "user").mkdir(exist_ok=True)
        (folder / "user" / "controls.ini").write_text("[game]\n" + "\n".join(lines) + "\n")
    source = own_copy(ROOT / "orig" / game, language, mods)
    command = [*program(game, form, configuration), "--game", source, "--user", folder / "user",
               *(() if fullscreen else ("--windowed",)), "--seconds", seconds, "--log", folder / "log.txt", "--shots", folder / "shots"]
    if script:
        command += ["--script", script]
    if disc:
        command += ["--disc", source]
    if hand:
        command += ["--display-input"]
    command += extra
    try:
        code = screen.run(command, seconds + 60 + 20 * filmed(script), display, room, rate, scale, hand, panel)
    except subprocess.TimeoutExpired:
        code = None
    finally:
        if language or mods:
            shutil.rmtree(source, ignore_errors=True)
    log = folder / "log.txt"
    pictures = [convert_picture(path) for path in sorted(folder.glob("shots/*.bmp"))]
    return code, log.read_text(encoding="utf-8", errors="replace") if log.exists() else "", pictures


def main():
    parser = argparse.ArgumentParser(description="Play a script in a hidden test run and save its pictures.")
    parser.add_argument("script", type=Path, nargs="?")
    parser.add_argument("--game", default="autumn")
    parser.add_argument("--form", choices=("cd", "patched"), default="patched")
    parser.add_argument("--seconds", type=int, default=30)
    parser.add_argument("--folder", type=Path)
    parser.add_argument("--release", action="store_true")
    parser.add_argument("--keep-user", action="store_true", help="keep the saved games of the last run")
    parser.add_argument("--saves", type=Path, help="folder with saved games to start with, it is copied")
    parser.add_argument("--original", action="store_true", help="the game's own code instead of our faster versions")
    parser.add_argument("--load", action="store_true", help="load the first saved game by itself")
    parser.add_argument("--new", action="store_true", help="start a new game by itself")
    parser.add_argument("--row", type=int, help="which saved game of the list --load takes, 2 is the second")
    parser.add_argument("--first-start", action="store_true", help="ask how to play, as in the very first start")
    parser.add_argument("--ride", action="store_true", help="F9 sits on the horse, with --load it happens by itself")
    parser.add_argument("--verify", action="store_true", help="run both and compare the results")
    parser.add_argument("--trace-graphics", action="store_true", help="log every kind of call to Direct3D and save the shaders")
    parser.add_argument("--repeatable", action="store_true", help="the clock moves by one frame with each picture, so equal runs give equal pictures")
    parser.add_argument("--speed", action="store_true", help="show frames as fast as possible and log how many")
    parser.add_argument("--real-pace", action="store_true", help="show frames as a player gets them, with VSync and the limit of the settings")
    parser.add_argument("--setting", action="append", default=[], help="a setting such as graphics=vulkan, may be repeated")
    parser.add_argument("--language", help="texts in another language, such as de")
    parser.add_argument("--mods", type=Path, help="folder with mods for this run, each in a folder of its own")
    parser.add_argument("--fullscreen", action="store_true", help="fill the hidden screen")
    parser.add_argument("--size", help="size of the window's inside, such as 1920x1080")
    parser.add_argument("--sound", action="store_true", help="save everything the run would play as sound.wav")
    parser.add_argument("--watch", action="store_true", help="write camera, sticks and touchpads of every picture to watch.csv")
    parser.add_argument("--screen", choices=screen.SCREENS, help="on Linux, the display server around the game")
    parser.add_argument("--scale", type=float, help="with --screen kwin, how large the desktop shows everything, such as 1.5")
    parser.add_argument("--hand", type=Path, help="with --screen kwin, a file for tools/hand.py: a real mouse and keyboard instead of simulated input")
    parser.add_argument("--panel", type=int, help="with --screen kwin, room taken away at the bottom, as the panel of a desktop does")
    parser.add_argument("--frame-rate", type=int, default=60, help="frames a second, 200 is a fast monitor")
    parser.add_argument("--measure", action="store_true", help="let the game find out what this computer can do")
    parser.add_argument("--as-if", metavar="CARD,PROCESSOR", help="with --measure, as on a computer whose card and processor need so many times longer")
    parser.add_argument("--cold-shaders", type=int, metavar="MS", help="as on a computer that has never seen our shaders and needs MS milliseconds more for each")
    arguments = parser.parse_args()
    if arguments.saves and arguments.keep_user:
        parser.error("--saves and --keep-user exclude each other")
    extra = [f"--{name}" for name in ("original", "verify", "speed", "real-pace", "repeatable", "trace-graphics", "load", "new", "ride", "first-start", "measure")
             if getattr(arguments, name.replace("-", "_"))]
    extra += ["--frame-rate", arguments.frame_rate]
    if arguments.as_if:
        extra += ["--as-if", arguments.as_if]
    if arguments.cold_shaders is not None:
        extra += ["--cold-shaders", arguments.cold_shaders]
    if arguments.row:
        extra += ["--row", arguments.row]
    if arguments.size:
        extra += ["--size", arguments.size]
    name = arguments.script.stem if arguments.script else "plain"
    folder = (arguments.folder or ROOT / "build" / "play" / arguments.game / name).resolve()
    if arguments.sound:
        extra += ["--sound", folder / "sound.raw"]
    if arguments.watch:
        extra += ["--watch", folder / "watch.csv"]
    code, log, pictures = play(arguments.game, arguments.form, folder, arguments.seconds,
                               arguments.script and arguments.script.resolve(), arguments.form == "cd",
                               "Release" if arguments.release else "Debug", arguments.keep_user,
                               extra, arguments.saves, arguments.fullscreen,
                               arguments.language, arguments.setting, arguments.screen, arguments.frame_rate,
                               room_for(arguments.size), arguments.scale, arguments.hand and arguments.hand.resolve(), arguments.panel, arguments.mods)
    if arguments.sound:
        convert_sound(folder / "sound.raw", log)
    print(log)
    print(f"exit code {code}, pictures in {folder / 'shots'}: {', '.join(p.name for p in pictures) or 'none'}")
    return 1 if code is None else code


if __name__ == "__main__":
    sys.exit(main())
