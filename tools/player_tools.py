"""Put together what reads and translates a disc on the player's computer, so that nobody has to install anything.

python tools/player_tools.py [--output FOLDER]     writes build/player

The folder holds a small part of Clang, the headers the translated code needs and what is known about the games. Clang is downloaded once, checked and kept in
build/deps/player. If tools/small_clang.py has made a small one in build/small-clang/output, that one goes into the package. Everything else is in season-riders-recomp.exe.
"""
import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import urllib.request
import zipfile
from pathlib import Path

import toolkit

ROOT = Path(__file__).resolve().parent.parent
DOWNLOADS = ROOT / "build" / "deps" / "player"
COMPILER = ROOT / "build" / "deps" / "compiler"
SMALL = ROOT / "build" / "small-clang" / "output"
LLVM = "llvm-mingw-20261215-ucrt-x86_64"
TARGET = "--target=x86_64-w64-mingw32"
DEFINITIONS = ("RECOMP_FIXED_HOST", "RECOMP_X87_PC", "RECOMP_MEM_BASE=0x100000000000ull", "SR_HOST_STAMP=0", "RECOMP_LOCAL_REGS", "RECOMP_X87_RING", "RECOMP_X87_LOCAL")
CLANG = (f"https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/{LLVM}.zip",
         "3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797")
CLANG_PARTS = {"bin/clang-23.exe": "bin/clang.exe", "bin/ld.lld.exe": "bin/ld.lld.exe", "bin/libLLVM-23.dll": "bin/libLLVM-23.dll", "bin/libclang-cpp.dll": "bin/libclang-cpp.dll", "bin/libc++.dll": "bin/libc++.dll",
               "bin/libunwind.dll": "bin/libunwind.dll", "LICENSE.TXT": "LICENSE.TXT",
               "lib/clang/23/lib/windows/libclang_rt.builtins-x86_64.a": "lib/libclang_rt.builtins-x86_64.a",
               "x86_64-w64-mingw32/share/mingw32/COPYING.MinGW-w64-runtime.txt": "COPYING.MinGW-w64-runtime.txt"}

OTHER_PROCESSORS = re.compile(r"/(?:armv7|aarch64|arm64ec|i686|python)[^/]*|/lib/clang/\d+/lib/windows/.*(?:arm|aarch64|i386)")


def fetch():
    url, expected = CLANG
    path = DOWNLOADS / url.rsplit("/", 1)[1]
    if not path.exists():
        print(f"downloading {path.name}", flush=True)
        DOWNLOADS.mkdir(parents=True, exist_ok=True)
        fresh = path.with_suffix(".part")
        with urllib.request.urlopen(url, timeout=60) as source, open(fresh, "wb") as out:
            shutil.copyfileobj(source, out, 1 << 20)
        fresh.replace(path)
    with open(path, "rb") as file:
        if hashlib.file_digest(file, "sha256").hexdigest() != expected:
            sys.exit(f"{path} is not the expected file, delete it and try again")
    return path


def copy(source, target):
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)


def whole_clang():
    folder = DOWNLOADS / LLVM
    if not all((folder / part).exists() for part in CLANG_PARTS):
        with zipfile.ZipFile(fetch()) as archive:
            names = [name for name in archive.namelist() if name.removeprefix(f"{LLVM}/") in CLANG_PARTS
                     or re.match(rf"{LLVM}/(?:include|lib/clang/23/include)/.*\.h$", name)]
            archive.extractall(DOWNLOADS, sorted(names, key=lambda name: name.endswith("LICENSE.TXT")))
    return folder


def build_compiler():
    """The whole compiler for our own programs, without the parts for other processors."""
    folder = COMPILER / LLVM
    if not (folder / "ready").exists():
        with zipfile.ZipFile(fetch()) as archive:
            archive.extractall(COMPILER, [name for name in archive.namelist() if not OTHER_PROCESSORS.search(name)])
        (folder / "ready").touch()
    return folder


def headers(clang, recomp):
    return headers_of([clang / "bin" / "clang-23.exe", TARGET, "-msse2"], recomp)


def headers_of(compiler, recomp):
    command = [*compiler, *(f"-D{name}" for name in DEFINITIONS), f"-I{recomp / 'runtime' / 'recomp32'}", f"-I{recomp / 'runtime' / 'native32'}", f"-I{ROOT / 'runtime'}",
               "-M", ROOT / "runtime" / "code_part.c"]
    listed = subprocess.run([str(part) for part in command], capture_output=True, text=True, check=True).stdout.replace("\\\n", " ").split(":", 1)[1]
    return [Path(re.sub(r"\\(.)", r"\1", name) if "\\ " in name else name).resolve() for name in re.findall(r"(?:\\ |\S)+", listed)]


def put_compiler(output, recomp):
    clang, parts = whole_clang(), dict(CLANG_PARTS)
    if (SMALL / "bin" / "llvm.exe").is_file():
        parts = {source: target for source, target in parts.items() if not source.startswith("bin/") and source != "LICENSE.TXT"}
        for name in ("bin/llvm.exe", "LICENSE.TXT"):
            copy(SMALL / name, output / "clang" / name)
    for source, target in parts.items():
        copy(clang / source, output / "clang" / target)
    places = ((clang.resolve(), output / "clang"), (recomp.resolve(), output / "pcrecomp"), (ROOT.resolve(), output))
    for path in headers(clang, recomp):
        source, target = next(place for place in places if path.is_relative_to(place[0]))
        copy(path, target / path.relative_to(source))


def build(output):
    recomp = toolkit.folder()
    fresh = output.with_name(f"{output.name}-{os.getpid()}")
    put_compiler(fresh, recomp)
    for path in sorted((ROOT / "config").glob("*.json")):
        copy(path, fresh / "config" / path.name)
    copy(recomp / "LICENSE", fresh / "pcrecomp" / "LICENSE")
    if output.exists():
        shutil.rmtree(output)
    fresh.rename(output)
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--output", type=Path, default=ROOT / "build" / "player")
    options = parser.parse_args()
    if options.output.exists() and not (options.output / "clang" / "LICENSE.TXT").exists():
        sys.exit(f"{options.output} is something else, it is not replaced")
    files = [path for path in build(options.output).rglob("*") if path.is_file()]
    print(f"{options.output}: {len(files)} files, {sum(path.stat().st_size for path in files) / 1e6:.0f} MB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
