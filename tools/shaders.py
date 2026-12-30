# From ReSettlered4 by fthomys, https://github.com/fthomys/ReSettlered4
# License: GPL-3.0-or-later. Changed for this project on 2026-12-27.
"""Compile runtime/shaders for Vulkan, Metal and Direct3D 12 and write runtime/scene_shaders.h and runtime/effect_shaders.h.

The header is in the repository, so a normal build needs no tools for shaders. This needs glslc and spirv-cross of the
Vulkan SDK, and fxc of the Windows SDK.
"""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "runtime" / "shaders"
OUTPUT = ROOT / "runtime" / "scene_shaders.h"
EFFECTS = ROOT / "runtime" / "effect_shaders.h"
KITS = Path("C:/Program Files (x86)/Windows Kits/10/bin")
VULKAN = sorted(Path("C:/VulkanSDK").glob("*/Bin"))


def run(program, *arguments):
    found = shutil.which(str(program), path=os.pathsep.join([os.environ.get("PATH", ""), *map(str, VULKAN)]))
    command = [found or program, *arguments]
    result = subprocess.run([str(part) for part in command], capture_output=True)
    if result.returncode:
        sys.exit(f"{command[0]} failed:\n{result.stdout.decode(errors='replace')}{result.stderr.decode(errors='replace')}")
    return result.stdout


def as_array(name, data):
    rows = (" ".join(f"0x{byte:02x}," for byte in data[at:at + 24]) for at in range(0, len(data), 24))
    return f"static const unsigned char {name}[{len(data)}] = {{\n" + "\n".join(f"    {row}" for row in rows) + "\n};\n"


def has(program):
    return shutil.which(str(program)) is not None or Path(program).is_file()


def write(output, guard, wanted, fxc):
    parts = [f"#ifndef {guard}\n#define {guard}\n"]
    with tempfile.TemporaryDirectory() as folder:
        for path, name, extra in wanted:
            stage = path.suffix[1:]
            spirv, hlsl, dxbc = (Path(folder) / f"{name}.{kind}" for kind in ("spv", "hlsl", "dxbc"))
            run("glslc", "-O", *extra, "-o", spirv, path)
            parts.append(as_array(f"{name}_{stage}_spirv", spirv.read_bytes()))
            bindings = ["--msl-decoration-binding"] if extra else []
            parts.append(as_array(f"{name}_{stage}_msl", run("spirv-cross", "--msl", "--msl-version", "20100", *bindings, spirv) + b"\0"))
            if fxc:
                hlsl.write_bytes(run("spirv-cross", "--hlsl", "--shader-model", "51", spirv))
                run(fxc, "/nologo", "/T", {"vert": "vs_5_1", "frag": "ps_5_1"}[stage], "/E", "main", "/O3", "/Fo", dxbc, hlsl)
            parts.append(as_array(f"{name}_{stage}_dxbc", dxbc.read_bytes() if fxc else b"\0"))
    parts.append("#endif\n")
    output.write_text("\n".join(parts), newline="\n")
    print(f"{output}: {output.stat().st_size // 1024} KB")


def main():
    fxc = os.environ.get("FXC") or max(KITS.glob("10.*/x64/fxc.exe"), default="fxc")
    fxc = fxc if has(fxc) else None
    scene = sorted(path for path in SOURCE.glob("*.*") if path.is_file())
    if fxc:
        write(OUTPUT, "SR_SCENE_SHADERS_H", [(path, path.stem, []) for path in scene], fxc)
    else:
        print(f"no fxc: {OUTPUT.name} stays as it is, and the effects do not work with DirectX 12 until this has run on Windows")
    effects = [(path, "world", ["-DEFFECTS"]) for path in scene] + [(SOURCE / "scene.frag", "ground", ["-DEFFECTS", "-DGROUND_ONLY"]), (SOURCE / "scene.frag", "above", ["-DEFFECTS", "-DGROUND_ONLY", "-DABOVE"]), (SOURCE / "scene.frag", "water", ["-DEFFECTS", "-DWATER"])]
    effects += [(path, path.stem, ["-DEFFECTS"]) for path in sorted((SOURCE / "effects").glob("*.*"))]
    write(EFFECTS, "SR_EFFECT_SHADERS_H", effects, fxc)


if __name__ == "__main__":
    main()
