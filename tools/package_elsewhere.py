"""Put the launcher into an AppImage on Linux, or into an app and a disk image on macOS.

python tools/package_elsewhere.py --build FOLDER [--version NAME]     writes to build/package

The game itself does not run there yet, so the package holds the launcher and the recompiler. It never holds a file of a game.
"""
import argparse
import hashlib
import os
import plistlib
import shutil
import stat
import subprocess
import sys
import urllib.request
from pathlib import Path

import package

ROOT = Path(__file__).resolve().parent.parent
LAUNCHER, RECOMP, NAME = "season-riders-launcher", "season-riders-recomp", "Season Riders Recompiled"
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


def put(source, target, program=False):
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)
    target.chmod(0o755 if program else 0o644)


def put_data(folder):
    files = {name: ROOT / name for name in package.TEXTS}
    files |= {f"config/{path.name}": path for path in sorted((ROOT / "config").glob("*.json"))}
    files |= {"runtime/code_part.c": ROOT / "runtime" / "code_part.c"}
    pictures = ROOT / "assets" / "launcher"
    files |= {f"launcher/{path.relative_to(pictures).as_posix()}": path for path in sorted(pictures.rglob("*")) if path.is_file()}
    wrong = package.forbidden(files)
    if wrong:
        sys.exit(f"these never go into a package: {', '.join(wrong)}")
    for name, path in files.items():
        put(path, folder / name)
    (folder / "package.txt").write_text("The launcher finds its files here and keeps the games in the folder of the user.\n", encoding="utf-8")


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
    for program in (LAUNCHER, RECOMP):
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
    put(build / LAUNCHER, programs / LAUNCHER, True)
    put(build / RECOMP, data / RECOMP, True)
    icons = work / "season-riders.iconset"
    icons.mkdir()
    for size in (16, 32, 128, 256, 512):
        run("sips", "-z", size, size, ROOT / "assets" / "launcher" / "window.png", "--out", icons / f"icon_{size}x{size}.png", stdout=subprocess.DEVNULL)
    run("iconutil", "-c", "icns", icons, "-o", data / "season-riders.icns")
    with open(app / "Contents" / "Info.plist", "wb") as file:
        plistlib.dump({"CFBundleName": NAME, "CFBundleDisplayName": NAME, "CFBundleIdentifier": IDENTIFIER, "CFBundleExecutable": LAUNCHER, "CFBundleIconFile": "season-riders",
                       "CFBundlePackageType": "APPL", "CFBundleShortVersionString": version, "CFBundleVersion": version, "LSMinimumSystemVersion": "11.0", "NSHighResolutionCapable": True}, file)
    run("codesign", "--force", "--sign", "-", data / RECOMP)
    run("codesign", "--force", "--sign", "-", app)
    run("codesign", "--verify", "--strict", app)
    (work / "image" / "Applications").symlink_to("/Applications")
    target = output / f"{name}-macos.dmg"
    run("hdiutil", "create", "-quiet", "-volname", NAME, "-srcfolder", work / "image", "-ov", "-format", "UDZO", target)
    return target


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", type=Path, required=True)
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
