"""Put together what reads and translates a disc on the player's computer, so that nobody has to install anything.

python tools/player_tools.py [--output FOLDER]     writes build/player

The folder holds Python, a small part of Clang, the translator, our tools and the headers the translated code needs. Python, Clang and the two
libraries are downloaded once, checked and kept in build/deps/player.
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

import compile as player
import toolkit

ROOT = Path(__file__).resolve().parent.parent
DOWNLOADS = ROOT / "build" / "deps" / "player"
LLVM = "llvm-mingw-20261215-ucrt-x86_64"
PACKAGES = "https://files.pythonhosted.org/packages/"
FILES = {
    "python": ("https://www.python.org/ftp/python/3.13.11/python-3.13.11-embed-amd64.zip",
               "1ec066fb61ba5e8c73e29e048cd07c26850f74585e3a116005135b31b8004890"),
    "clang": (f"https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/{LLVM}.zip",
              "3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797"),
    "capstone": (PACKAGES + "50/e6/6f06fdb6a9ed32b2f7cd9c036b92d5324112c3ef7080f2c71efc367d40dd/capstone-5.0.9-py3-none-win_amd64.whl",
                 "732cedbbb56d42e723f14d7af6387f1454194a820b4b96b56d1e53f865ef85d0"),
    "pefile": (PACKAGES + "54/16/12b82f791c7f50ddec566873d5bdd245baa1491bac11d15ffb98aecc8f8b/pefile-2024.8.26-py3-none-any.whl",
               "76f8b485dcd3b1bb8166f1128d395fa3d87af26360c2358fb75b80019b957c6f"),
}
PYTHON_PARTS = ("python.exe", "python313.dll", "python3.dll", "python313.zip", "vcruntime140.dll", "vcruntime140_1.dll", "LICENSE.txt", "_ctypes.pyd",
                "libffi-8.dll", "_multiprocessing.pyd", "_queue.pyd", "_socket.pyd", "select.pyd", "_bz2.pyd", "_lzma.pyd", "unicodedata.pyd")
SEARCH = "python313.zip\n.\nlibraries\n../tools\n"
CLANG_PARTS = {"bin/clang-23.exe": "bin/clang.exe", "bin/ld.lld.exe": "bin/ld.lld.exe", "bin/llvm-nm.exe": "bin/llvm-nm.exe",
               "bin/libLLVM-23.dll": "bin/libLLVM-23.dll", "bin/libclang-cpp.dll": "bin/libclang-cpp.dll", "bin/libc++.dll": "bin/libc++.dll",
               "bin/libunwind.dll": "bin/libunwind.dll", "LICENSE.TXT": "LICENSE.TXT",
               "lib/clang/23/lib/windows/libclang_rt.builtins-i386.a": "lib/clang/23/lib/windows/libclang_rt.builtins-i386.a",
               "i686-w64-mingw32/share/mingw32/COPYING.MinGW-w64-runtime.txt": "COPYING.MinGW-w64-runtime.txt"}
TOOLS = ("install.py", "unpack.py", "lift.py", "compile.py", "toolkit.py", "build.py")
TRANSLATOR = ("tools/pe", "tools/disasm", "tools/lift", "tools/assets/isextract.py", "LICENSE", toolkit.STAMP)


def fetch(name):
    url, expected = FILES[name]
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


def put_python(output):
    folder = output / "python"
    with zipfile.ZipFile(fetch("python")) as archive:
        for name in PYTHON_PARTS:
            archive.extract(name, folder)
    (folder / "python313._pth").write_text(SEARCH, newline="\n")
    for name in ("capstone", "pefile"):
        with zipfile.ZipFile(fetch(name)) as archive:
            for entry in archive.namelist():
                if not re.search(r"/include/|/lib/.*\.(?:a|lib)$|/RECORD$", entry):
                    archive.extract(entry, folder / "libraries")


def whole_clang():
    folder = DOWNLOADS / LLVM
    if not (folder / "LICENSE.TXT").exists():
        with zipfile.ZipFile(fetch("clang")) as archive:
            names = [name for name in archive.namelist() if name.removeprefix(f"{LLVM}/") in CLANG_PARTS
                     or re.match(rf"{LLVM}/(?:include|lib/clang/23/include)/.*\.h$", name)]
            archive.extractall(DOWNLOADS, sorted(names, key=lambda name: name.endswith("LICENSE.TXT")))
    return folder


def headers(clang, recomp):
    command = [clang / "bin" / "clang-23.exe", player.TARGET, *player.FLAGS, *(f"-D{name}" for name in player.DEFINITIONS),
               f"-I{recomp / 'runtime' / 'recomp32'}", f"-I{recomp / 'runtime' / 'native32'}", f"-I{ROOT / 'runtime'}", "-M", ROOT / "runtime" / "code_part.c"]
    listed = player.run(command).replace("\\\n", " ").split(":", 1)[1]
    return [Path(re.sub(r"\\(.)", r"\1", name) if "\\ " in name else name).resolve() for name in re.findall(r"(?:\\ |\S)+", listed)]


def put_compiler(output, recomp):
    clang = whole_clang()
    for source, target in CLANG_PARTS.items():
        copy(clang / source, output / "clang" / target)
    places = ((clang.resolve(), output / "clang"), (recomp.resolve(), output / "pcrecomp"), (ROOT.resolve(), output))
    for path in headers(clang, recomp):
        source, target = next(place for place in places if path.is_relative_to(place[0]))
        copy(path, target / path.relative_to(source))


def put_tools(output, recomp):
    for name in TOOLS:
        copy(ROOT / "tools" / name, output / "tools" / name)
    for path in sorted((ROOT / "config").glob("*.json")):
        copy(path, output / "config" / path.name)
    for name in TRANSLATOR:
        source = recomp / name
        for path in sorted(source.glob("*.py")) if source.is_dir() else [source]:
            if not path.name.startswith("test_"):
                copy(path, output / "pcrecomp" / path.relative_to(recomp))


def build(output):
    recomp = toolkit.folder()
    fresh = output.with_name(f"{output.name}-{os.getpid()}")
    put_python(fresh)
    put_compiler(fresh, recomp)
    put_tools(fresh, recomp)
    if output.exists():
        shutil.rmtree(output)
    fresh.rename(output)
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--output", type=Path, default=ROOT / "build" / "player")
    options = parser.parse_args()
    if options.output.exists() and not (options.output / "python" / "python313._pth").exists():
        sys.exit(f"{options.output} is something else, it is not replaced")
    files = [path for path in build(options.output).rglob("*") if path.is_file()]
    print(f"{options.output}: {len(files)} files, {sum(path.stat().st_size for path in files) / 1e6:.0f} MB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
