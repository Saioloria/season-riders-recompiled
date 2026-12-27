"""Put everything a player needs into the setup program and into a ZIP, or on Linux and macOS into what tools/package_elsewhere.py makes.

python tools/package.py [--build FOLDER] [--version NAME]     writes to build/package

The package holds our own files and the tools from tools/player_tools.py, which read and translate the player's own disc.
It never takes a program with translated code of a game.
"""
import argparse
import fnmatch
import io
import sys
import zipfile
from pathlib import Path

import player_tools

ROOT = Path(__file__).resolve().parent.parent
PROGRAM = "season-riders-launcher.exe"
GAME = "season-riders-game.exe"
RECOMP = "season-riders-recomp.exe"
SETUP = "season-riders-setup.exe"
TEXTS = ("LICENSE", "LEGAL.md", "CREDITS.md")
PLAYER = ROOT / "build" / "player"
NEVER = ("season-riders-20*", "code.dll", "*.pxo", "*.csa", "*.pxw", "*.sav", "PXStudio*", "d3dx9_*", "recomp_[0-9]*")


def contents(folder, root=ROOT, player=PLAYER):
    files = {name: folder / name for name in (PROGRAM, GAME, RECOMP)}
    files |= {path.relative_to(player).as_posix(): path for path in sorted(player.rglob("*")) if path.is_file()}
    files |= {name: root / name for name in TEXTS}
    pictures = root / "assets" / "launcher"
    files |= {f"launcher/{path.relative_to(pictures).as_posix()}": path for path in sorted(pictures.rglob("*")) if path.is_file()}
    return files


def forbidden(files):
    return [name for name in files if any(fnmatch.fnmatch(name.rsplit("/", 1)[-1].lower(), pattern.lower()) for pattern in NEVER)]


def pack(files):
    data = io.BytesIO()
    with zipfile.ZipFile(data, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as package:
        for name, path in files.items():
            info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            package.writestr(info, path.read_bytes())
    return data.getvalue()


def main():
    if sys.platform != "win32":
        import package_elsewhere
        return package_elsewhere.main()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", type=Path, default=ROOT / "build" / "x64" / "Release")
    parser.add_argument("--output", type=Path, default=ROOT / "build" / "package")
    parser.add_argument("--version", default="", help="part of the names of the files")
    options = parser.parse_args()
    files = contents(options.build, player=player_tools.build(PLAYER))
    wrong = forbidden(files)
    if wrong:
        print(f"these never go into a package: {', '.join(wrong)}", file=sys.stderr)
        return 1
    missing = [str(path) for path in (*files.values(), options.build / SETUP) if not path.is_file()]
    if missing:
        print(f"missing: {', '.join(missing)}", file=sys.stderr)
        return 1
    options.output.mkdir(parents=True, exist_ok=True)
    data, name = pack(files), "-".join(filter(None, ("season-riders", options.version, "windows-x86_64")))
    for path, start in ((options.output / f"{name}-setup.exe", (options.build / SETUP).read_bytes()), (options.output / f"{name}.zip", b"")):
        path.write_bytes(start + data)
        print(f"{path}: {len(files)} files, {path.stat().st_size / 1e6:.1f} MB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
