# After tools/android_clang.py of The Found Expedition by fthomys, https://github.com/fthomys/the-found-expedition
# License: GPL-3.0-or-later. Changed for this project on 2026-12-27.
"""Build the small Clang that compiles the translated code on the player's computer.

python tools/small_clang.py OUTPUT [--work FOLDER] [--jobs N]

Clang and LLD in one program without libraries, for the processor it is built on alone. Compiling LLVM takes an hour or more, so GitHub does it
(.github/workflows/compiler.yml) and keeps the result. Needs CMake, Ninja and a C++ compiler; on Windows run it in a developer prompt.
"""
import argparse
import hashlib
import os
import platform
import shutil
import subprocess
import sys
import tarfile
import urllib.request
from pathlib import Path

VERSION = "23.1.8"
SOURCE = f"https://github.com/llvm/llvm-project/releases/download/llvmorg-{VERSION}/llvm-project-{VERSION}.src.tar.xz"
CHECKSUM = "3c29e3e3f31b01df916fabbbf3590bb1901e6e88f96daa1891f9722a33916433"
PARTS = {"cmake", "llvm", "clang", "lld", "libc", "libunwind", "third-party"}
LEFT_OUT = {"test", "unittests"}
SETTINGS = {
    "CMAKE_BUILD_TYPE": "MinSizeRel",
    "CMAKE_MSVC_RUNTIME_LIBRARY": "MultiThreaded",
    "LLVM_ENABLE_PROJECTS": "clang;lld",
    "LLVM_TOOL_LLVM_DRIVER_BUILD": "ON",
    "LLVM_PARALLEL_LINK_JOBS": "1",
}
OLDEST_MACOS = "11.0"
SYSTEMS = {
    "win32": {"LLVM_TARGETS_TO_BUILD": "X86", "LLVM_DEFAULT_TARGET_TRIPLE": "x86_64-w64-windows-gnu"},
    "linux": {"LLVM_TARGETS_TO_BUILD": "X86", "LLVM_DEFAULT_TARGET_TRIPLE": "x86_64-unknown-linux-gnu", "LLVM_STATIC_LINK_CXX_STDLIB": "ON"},
    "darwin": {"LLVM_TARGETS_TO_BUILD": "AArch64" if platform.machine() == "arm64" else "X86", "CMAKE_OSX_DEPLOYMENT_TARGET": OLDEST_MACOS,
               "LLVM_DEFAULT_TARGET_TRIPLE": f"{platform.machine()}-apple-macos{OLDEST_MACOS}"},
}
OFF = ("LLVM_ENABLE_ZLIB", "LLVM_ENABLE_ZSTD", "LLVM_ENABLE_LIBXML2", "LLVM_ENABLE_LIBEDIT", "LLVM_ENABLE_CURL", "LLVM_ENABLE_HTTPLIB", "LLVM_ENABLE_LIBPFM",
       "LLVM_ENABLE_PLUGINS", "LLVM_ENABLE_ASSERTIONS", "LLVM_ENABLE_BINDINGS", "LLVM_ENABLE_DIA_SDK", "LLVM_INCLUDE_TESTS", "LLVM_INCLUDE_EXAMPLES",
       "LLVM_INCLUDE_BENCHMARKS", "LLVM_INCLUDE_DOCS", "CLANG_ENABLE_STATIC_ANALYZER", "CLANG_ENABLE_OBJC_REWRITER", "CLANG_PLUGIN_SUPPORT",
       "CLANG_INCLUDE_TESTS", "CLANG_INCLUDE_DOCS", "LLVM_APPEND_VC_REV")
OTHER_TOOLS = ("DSYMUTIL", "LLVM_AR", "LLVM_CGDATA", "LLVM_CXXFILT", "LLVM_DEBUGINFOD_FIND", "LLVM_DWP", "LLVM_GSYMUTIL", "LLVM_IFS", "LLVM_LIBTOOL_DARWIN",
               "LLVM_LIPO", "LLVM_ML", "LLVM_MT", "LLVM_NM", "LLVM_OBJCOPY", "LLVM_OBJDUMP", "LLVM_OFFLOAD_BINARY", "LLVM_PROFDATA", "LLVM_RC", "LLVM_READOBJ",
               "LLVM_READTAPI", "LLVM_SHLIB", "LLVM_SIZE", "LLVM_SYMBOLIZER", "LLVM_COV", "SANCOV")


def fetch(work):
    folder = work / f"llvm-project-{VERSION}.src"
    if (folder / "ready").exists():
        return folder
    archive = work / SOURCE.rsplit("/", 1)[1]
    work.mkdir(parents=True, exist_ok=True)
    if not archive.exists():
        print(f"downloading {archive.name}", flush=True)
        urllib.request.urlretrieve(SOURCE, archive)
    with open(archive, "rb") as file:
        if hashlib.file_digest(file, "sha256").hexdigest() != CHECKSUM:
            sys.exit(f"{archive} is not the expected file, delete it and try again")
    with tarfile.open(archive) as files:
        for entry in files:
            parts = entry.name.split("/")[1:]
            if len(parts) == 1 and entry.isfile() or parts and parts[0] in PARTS and not LEFT_OUT & set(parts):
                files.extract(entry, work, filter="data")
    (folder / "ready").touch()
    return folder


def build(work, jobs):
    source, target = fetch(work), work / "build"
    options = {**SETTINGS, **SYSTEMS[sys.platform], **dict.fromkeys(OFF, "OFF"), **{f"LLVM_TOOL_{name}_BUILD": "OFF" for name in OTHER_TOOLS}}
    subprocess.run(["cmake", "-G", "Ninja", "-S", source / "llvm", "-B", target, *(f"-D{name}={value}" for name, value in options.items())], check=True)
    subprocess.run(["cmake", "--build", target, "--parallel", str(jobs), "--target", "llvm-driver", "clang-resource-headers"], check=True)
    return source, target


def shrink(program):
    if sys.platform == "win32":
        return
    subprocess.run(["strip", *(["-x"] if sys.platform == "darwin" else []), program], check=True)
    if sys.platform == "darwin":
        subprocess.run(["codesign", "--force", "--sign", "-", program], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("output", type=Path)
    parser.add_argument("--work", type=Path, default=Path("build") / "small-clang")
    parser.add_argument("--jobs", type=int, default=os.cpu_count())
    options = parser.parse_args()
    source, target = build(options.work, options.jobs)
    ending = ".exe" if os.name == "nt" else ""
    (options.output / "bin").mkdir(parents=True, exist_ok=True)
    shutil.copy2(target / "bin" / f"llvm{ending}", options.output / "bin" / f"llvm{ending}")
    shrink(options.output / "bin" / f"llvm{ending}")
    headers = VERSION.split(".")[0]
    shutil.copytree(target / "lib" / "clang" / headers / "include", options.output / "lib" / "clang" / headers / "include", dirs_exist_ok=True)
    shutil.copyfile(source / "llvm" / "LICENSE.TXT", options.output / "LICENSE.TXT")
    size = (options.output / "bin" / f"llvm{ending}").stat().st_size
    print(f"{options.output}: Clang and LLD {VERSION} in one program, {size / 1e6:.0f} MB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
