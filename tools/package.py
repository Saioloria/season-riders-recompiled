"""Put the launcher into the setup program.

python tools/package.py [--build FOLDER]     writes build/package/season-riders-setup.exe

The package holds our own files and the library of DXVK. It never takes a program with translated code of a game.
"""
import argparse
import io
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PROGRAM = "season-riders-launcher.exe"
SETUP = "season-riders-setup.exe"
TEXTS = ("LICENSE", "LEGAL.md", "CREDITS.md")
DXVK = "launcher/dxvk/d3d9.dll"


def contents(folder, root=ROOT):
    files = {name: folder / name for name in (PROGRAM, DXVK)}
    files |= {name: root / name for name in TEXTS}
    pictures = root / "assets" / "launcher"
    files |= {f"launcher/{path.relative_to(pictures).as_posix()}": path for path in sorted(pictures.rglob("*")) if path.is_file()}
    return files


def pack(files):
    data = io.BytesIO()
    with zipfile.ZipFile(data, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as package:
        for name, path in files.items():
            info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            package.writestr(info, path.read_bytes())
    return data.getvalue()


def main():
    parser = argparse.ArgumentParser(description="Put the launcher into the setup program.")
    parser.add_argument("--build", type=Path, default=ROOT / "build" / "x86" / "Release")
    parser.add_argument("--output", type=Path, default=ROOT / "build" / "package" / SETUP)
    options = parser.parse_args()
    files = contents(options.build)
    missing = [str(path) for path in (*files.values(), options.build / SETUP) if not path.is_file()]
    if missing:
        print(f"missing: {', '.join(missing)}", file=sys.stderr)
        return 1
    options.output.parent.mkdir(parents=True, exist_ok=True)
    options.output.write_bytes((options.build / SETUP).read_bytes() + pack(files))
    print(f"{options.output}: {len(files)} files, {options.output.stat().st_size / 1e6:.1f} MB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
