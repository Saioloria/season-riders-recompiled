"""Put everything a player needs into an AppImage on Linux, or into an app and a disk image on macOS.

python tools/package_elsewhere.py --build FOLDER [--version NAME]     writes to build/package

The package holds the launcher, the recompiler, the program that runs the games, the small Clang of tools/small_clang.py and the headers for the translated code.
It never holds a file of a game.
"""
import argparse
import hashlib
import os
import platform
import plistlib
import shutil
import stat
import subprocess
import sys
import time
import urllib.request
from pathlib import Path

import package
import player_tools
import toolkit

ROOT = Path(__file__).resolve().parent.parent
LAUNCHER, RECOMP, GAME, NAME = "season-riders-launcher", "season-riders-recomp", "season-riders-game", "Season Riders Recompiled"
PAUSES = (5, 15, 30)
DOCK_ICON_SHARE = 0.8
COMPILER = Path("clang") / "bin" / "llvm"
IDENTIFIER = "io.github.saioloria.season-riders-recompiled"
TOOL = "https://github.com/AppImage/appimagetool/releases/download/1.9.0/appimagetool-x86_64.AppImage"
TOOL_SUM = "46fdd785094c7f6e545b61afcfb0f3d98d8eab243f644b4b17698c01d06083d1"
DESKTOP = f"""[Desktop Entry]
Type=Application
Name={NAME}
Exec={LAUNCHER}
Icon=season-riders
Categories=Game;
Terminal=false
"""


def run(*command, **more):
    subprocess.run([str(part) for part in command], check=True, **more)


def run_patiently(*command):
    for wait in PAUSES:
        try:
            return run(*command)
        except subprocess.CalledProcessError as problem:
            print(f"{command[0]} failed with {problem.returncode}, once more in {wait} seconds", flush=True)
            time.sleep(wait)
    return run(*command)


def put(source, target, program=False):
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)
    target.chmod(0o755 if program else 0o644)


def put_data(folder):
    files = {name: ROOT / name for name in package.TEXTS}
    files |= {f"config/{path.name}": path for path in sorted((ROOT / "config").glob("*.json"))}
    files |= {"runtime/code_part.c": ROOT / "runtime" / "code_part.c"}
    files |= {f"runtime/{path.name}": path for path in sorted((ROOT / "runtime").glob("*.h"))}
    files |= {f"runtime/bare/{path.name}": path for path in sorted((ROOT / "runtime" / "bare").iterdir())}
    recomp = toolkit.folder()
    files |= {f"pcrecomp/{path.relative_to(recomp).as_posix()}": path for part in ("recomp32", "native32") for path in sorted((recomp / "runtime" / part).glob("*.h"))}
    files |= {"pcrecomp/LICENSE": recomp / "LICENSE"}
    pictures = ROOT / "assets" / "launcher"
    files |= {f"launcher/{path.relative_to(pictures).as_posix()}": path for path in sorted(pictures.rglob("*")) if path.is_file()}
    wrong = package.forbidden(files)
    if wrong:
        sys.exit(f"these never go into a package: {', '.join(wrong)}")
    for name, path in files.items():
        put(path, folder / name)
    (folder / "package.txt").write_text("The launcher finds its files here and keeps the games in the folder of the user.\n", encoding="utf-8")


def put_compiler(folder):
    small = player_tools.SMALL.resolve()
    program = small / "bin" / "llvm"
    if not program.is_file():
        print(f"there is no {program}: this package needs an installed clang or gcc", flush=True)
        return False
    put(program, folder / COMPILER, True)
    put(small / "LICENSE.TXT", folder / "clang" / "LICENSE.TXT")
    for path in player_tools.headers_of([program, "clang", "-nostdlibinc", "-isystem", ROOT / "runtime" / "bare"], toolkit.folder()):
        if path.is_relative_to(small):
            put(path, folder / "clang" / path.relative_to(small))
    return True


def fetch_tool(folder):
    path = folder / "appimagetool"
    data = urllib.request.urlopen(TOOL, timeout=60).read()
    if hashlib.sha256(data).hexdigest() != TOOL_SUM:
        sys.exit(f"{TOOL} is not the file we know: {hashlib.sha256(data).hexdigest()}")
    path.write_bytes(data)
    path.chmod(path.stat().st_mode | stat.S_IXUSR)
    return path


def make_appimage(build, work, output, name):
    app = work / "AppDir"
    programs = app / "usr" / "bin"
    put_data(programs)
    put_compiler(programs)
    for program in (LAUNCHER, RECOMP, GAME):
        put(build / program, programs / program, True)
    (app / "season-riders.desktop").write_text(DESKTOP, encoding="utf-8")
    put(ROOT / "assets" / "launcher" / "window.png", app / "season-riders.png")
    (app / "AppRun").symlink_to(f"usr/bin/{LAUNCHER}")
    target = output / f"{name}-linux-x86_64.AppImage"
    run(fetch_tool(work), "--no-appstream", app, target, env={**os.environ, "ARCH": "x86_64", "APPIMAGE_EXTRACT_AND_RUN": "1"})
    return target


def make_disk_image(build, work, output, name, version):
    app = work / "image" / f"{NAME}.app"
    programs, data = app / "Contents" / "MacOS", app / "Contents" / "Resources"
    put_data(data)
    tools = (RECOMP, GAME, *([COMPILER] if put_compiler(data) else []))
    put(build / LAUNCHER, programs / LAUNCHER, True)
    for program in (RECOMP, GAME):
        put(build / program, data / program, True)
    icons = work / "season-riders.iconset"
    icons.mkdir()
    for size in (16, 32, 128, 256, 512):
        picture, inner = icons / f"icon_{size}x{size}.png", round(size * DOCK_ICON_SHARE)
        run("sips", "-z", inner, inner, ROOT / "assets" / "launcher" / "window.png", "--out", picture, stdout=subprocess.DEVNULL)
        run("sips", "--padToHeightWidth", size, size, picture, stdout=subprocess.DEVNULL)
    run("iconutil", "-c", "icns", icons, "-o", data / "season-riders.icns")
    with open(app / "Contents" / "Info.plist", "wb") as file:
        plistlib.dump({"CFBundleName": NAME, "CFBundleDisplayName": NAME, "CFBundleIdentifier": IDENTIFIER, "CFBundleExecutable": LAUNCHER, "CFBundleIconFile": "season-riders",
                       "CFBundlePackageType": "APPL", "CFBundleShortVersionString": version, "CFBundleVersion": version, "LSMinimumSystemVersion": "11.0", "NSHighResolutionCapable": True}, file)
    for program in tools:
        run("codesign", "--force", "--sign", "-", data / program)
    run("codesign", "--force", "--sign", "-", app)
    run("codesign", "--verify", "--strict", app)
    (work / "image" / "Applications").symlink_to("/Applications")
    target = output / f"{name}-macos-{platform.machine()}.dmg"
    run_patiently("hdiutil", "create", "-volname", NAME, "-srcfolder", work / "image", "-ov", "-format", "UDZO", target)
    return target


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", type=Path, default=ROOT / "build" / "x64" / "Release")
    parser.add_argument("--output", type=Path, default=ROOT / "build" / "package")
    parser.add_argument("--version", default="", help="part of the names of the files")
    options = parser.parse_args()
    build, output, work = options.build.resolve(), options.output.resolve(), ROOT / "build" / "package-work"
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    output.mkdir(parents=True, exist_ok=True)
    name = "-".join(filter(None, ("season-riders", options.version)))
    if sys.platform == "darwin":
        target = make_disk_image(build, work, output, name, options.version or "0")
    else:
        target = make_appimage(build, work, output, name)
    print(f"{target}: {target.stat().st_size / 1e6:.1f} MB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
