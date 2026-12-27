"""Compile translated code with Clang and link it against the finished program.

python tools/compile.py ENGINE [--form patched] [--compiler FOLDER] [--host season-riders-game.exe]

Writes gen/<engine>/code.dll, which season-riders-game.exe loads with --code. The program is always at the same address, so the code
gets plain addresses for everything it takes from it. Nothing but the compiler is needed for this.
"""
import argparse
import concurrent.futures
import os
import re
import struct
import subprocess
import sys
from pathlib import Path

import toolkit

ROOT = Path(__file__).resolve().parent.parent
TARGET = "--target=i686-w64-mingw32"
BASE = 0x10000000
DEFINITIONS = ("RECOMP_FIXED_HOST", "RECOMP_X87_PC", "RECOMP_FLAT_MEMORY", "RECOMP_LOCAL_REGS", "RECOMP_X87_RING", "RECOMP_X87_LOCAL",
               "RECOMP_RESOLVE_CACHE=16384")
FLAGS = ("-O2", "-fwrapv", "-fno-strict-aliasing", "-msse2", "-mfpmath=sse", "-fno-ident", "-w")
HOST = "_season_riders_host"
KEY = "code.key"
POINTERS = {"__imp___setjmp3": "_code_setjmp", "__imp____acrt_iob_func": "_code_streams"}
QUIET = {"creationflags": subprocess.CREATE_NO_WINDOW} if os.name == "nt" else {}


class CompileError(Exception):
    pass


def run(command):
    result = subprocess.run([str(part) for part in command], capture_output=True, text=True, errors="replace", **QUIET)
    if result.returncode:
        raise CompileError(f"{Path(command[0]).name}: {(result.stderr or result.stdout)[-2000:]}")
    return result.stdout


def stamp(host):
    with open(host, "rb") as file:
        file.seek(0x3C)
        file.seek(struct.unpack("<I", file.read(4))[0] + 8)
        return struct.unpack("<I", file.read(4))[0]


def is_current(folder, host):
    key = folder / KEY
    return (folder / "code.dll").is_file() and key.is_file() and key.read_text() == f"{stamp(host):08x}"


def addresses(host):
    names = {}
    for line in host.with_suffix(".map").read_text(errors="replace").splitlines():
        match = re.match(r"\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s", line)
        if match:
            names.setdefault(match[1], int(match[2], 16))
    return names


def write_symbols(path, needed, host):
    known = {**addresses(host), HOST: stamp(host)}
    missing = [name for name in needed if POINTERS.get(name, name) not in known]
    if missing:
        raise CompileError(f"not in {host.name}: {', '.join(missing)}")
    path.write_text("".join(f".globl {name}\n.set {name}, {known[POINTERS.get(name, name)]:#x}\n" for name in needed))


def names_outside(tool, objects):
    listing = run([tool, *objects])
    wanted = set(re.findall(r"^\s+U (\S+)", listing, re.M))
    own = set(re.findall(r"^\S+ [A-TV-Z] (\S+)", listing, re.M))
    return sorted(wanted - own)


def build(source, output, compiler, host, includes, jobs, progress=lambda part: None):
    clang, folder = compiler / "bin" / "clang.exe", output.parent / "objects"
    folder.mkdir(parents=True, exist_ok=True)
    (output.parent / KEY).unlink(missing_ok=True)
    options = [TARGET, *FLAGS, *(f"-D{name}" for name in DEFINITIONS), *(f"-I{path}" for path in includes)]
    files = [*sorted(source.glob("*.c"), key=lambda path: -path.stat().st_size), includes[-1] / "code_part.c"]
    objects, done = [folder / f"{path.stem}.o" for path in files], 0
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        work = [pool.submit(run, [clang, *options, "-c", path, "-o", target]) for path, target in zip(files, objects)]
        for finished in concurrent.futures.as_completed(work):
            finished.result()
            done += 1
            progress(done / (len(files) + 1))
    helpers = next(compiler.glob("lib/clang/*/lib/windows/libclang_rt.builtins-i386.a"))
    inside = set(re.findall(r"^\S+ T (\S+)", run([compiler / "bin" / "llvm-nm.exe", helpers]), re.M))
    symbols = folder / "host.s"
    write_symbols(symbols, [name for name in names_outside(compiler / "bin" / "llvm-nm.exe", objects) if name not in inside], host)
    run([clang, TARGET, "-c", symbols, "-o", folder / "host.o"])
    listing = folder / "link.txt"
    listing.write_text("\n".join(f'"{path.as_posix()}"' for path in (*objects, folder / "host.o", helpers)))
    run([compiler / "bin" / "ld.lld.exe", "-m", "i386pe", "-shared", "--image-base", hex(BASE), "--disable-dynamicbase", "--entry", "_season_riders_start@12", "-o", output, f"@{listing}"])
    (output.parent / KEY).write_text(f"{stamp(host):08x}")
    progress(1)


def default_compiler():
    return ROOT / "clang" if toolkit.is_packaged() else ROOT / "build" / "player" / "clang"


def default_host():
    return (ROOT if toolkit.is_packaged() else ROOT / "build" / "x86" / "Release") / "season-riders-game.exe"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("engine")
    parser.add_argument("--form", choices=("cd", "patched"), default="patched")
    parser.add_argument("--gen", type=Path, default=ROOT / "gen")
    parser.add_argument("--compiler", type=Path, default=default_compiler())
    parser.add_argument("--host", type=Path, default=default_host())
    parser.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) - 1))
    arguments = parser.parse_args()
    recomp = toolkit.folder() / "runtime"
    folder = arguments.gen / (arguments.engine + ("-patched" if arguments.form == "patched" else ""))
    try:
        build(folder / "src", folder / "code.dll", arguments.compiler, arguments.host, [recomp / "recomp32", recomp / "native32", ROOT / "runtime"], arguments.jobs,
              lambda part: print(f"part {part:.3f}", flush=True))
    except CompileError as error:
        print(error, file=sys.stderr)
        return 1
    print(f"{folder / 'code.dll'}: {(folder / 'code.dll').stat().st_size / 1e6:.1f} MB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
