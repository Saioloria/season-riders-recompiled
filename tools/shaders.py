# From ReSettlered4 by fthomys, https://github.com/fthomys/ReSettlered4
# License: GPL-3.0-or-later. Changed for this project on 2026-12-27.
"""Compile runtime/shaders for Vulkan, Metal and Direct3D 12 and write runtime/scene_shaders.h.

The header is in the repository, so a normal build needs no tools for shaders. This needs glslc and spirv-cross in the PATH, and fxc of the
Windows SDK.
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "runtime" / "shaders"
OUTPUT = ROOT / "runtime" / "scene_shaders.h"
KITS = Path("C:/Program Files (x86)/Windows Kits/10/bin")


def run(*command):
    result = subprocess.run([str(part) for part in command], capture_output=True)
    if result.returncode:
        sys.exit(f"{command[0]} failed:\n{result.stdout.decode(errors='replace')}{result.stderr.decode(errors='replace')}")
    return result.stdout


def as_array(name, data):
    rows = (" ".join(f"0x{byte:02x}," for byte in data[at:at + 24]) for at in range(0, len(data), 24))
    return f"static const unsigned char {name}[{len(data)}] = {{\n" + "\n".join(f"    {row}" for row in rows) + "\n};\n"


def main():
    fxc = os.environ.get("FXC") or max(KITS.glob("10.*/x64/fxc.exe"), default="fxc")
    parts = ["#ifndef SR_SCENE_SHADERS_H\n#define SR_SCENE_SHADERS_H\n"]
    with tempfile.TemporaryDirectory() as folder:
        for path in sorted(SOURCE.glob("*.*")):
            name, stage = path.stem, path.suffix[1:]
            spirv, hlsl, dxbc = (Path(folder) / f"{name}.{kind}" for kind in ("spv", "hlsl", "dxbc"))
            run("glslc", "-O", "-o", spirv, path)
            hlsl.write_bytes(run("spirv-cross", "--hlsl", "--shader-model", "51", spirv))
            run(fxc, "/nologo", "/T", {"vert": "vs_5_1", "frag": "ps_5_1"}[stage], "/E", "main", "/O3", "/Fo", dxbc, hlsl)
            parts.append(as_array(f"{name}_{stage}_spirv", spirv.read_bytes()))
            parts.append(as_array(f"{name}_{stage}_msl", run("spirv-cross", "--msl", "--msl-version", "20100", spirv) + b"\0"))
            parts.append(as_array(f"{name}_{stage}_dxbc", dxbc.read_bytes()))
    parts.append("#endif\n")
    OUTPUT.write_text("\n".join(parts), newline="\n")
    print(f"{OUTPUT}: {OUTPUT.stat().st_size // 1024} KB")


if __name__ == "__main__":
    main()
