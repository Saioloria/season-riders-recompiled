import argparse
import hashlib
import json
import re
import struct
import sys
import time
from pathlib import Path

from capstone import CS_ARCH_X86, CS_MODE_32, Cs

ROOT = Path(__file__).resolve().parent.parent
PCRECOMP = ROOT / "pcrecomp" / "tools"
DEFAULT_ENGINE = "2007-12"

sys.path[:0] = [str(PCRECOMP / name) for name in ("pe", "disasm", "lift")]

import disasm32
import drive32
from pe_analyze import analyze_pe

import unpack


class LiftError(Exception):
    pass


def find_executable(engine, form, orig, config):
    _, games = unpack.load_config(config)
    name = unpack.EXE if form == "cd" else unpack.PATCHED_EXE
    for game, data in games.items():
        path = orig / game / name
        if data["engine"] == engine and path.exists():
            return path
    raise LiftError(f"no {form} executable of {engine} in {orig}, run tools/unpack.py first")


def make_catalog(executable, target, entries):
    seeds = target / "seeds.json"
    catalog = target / "functions.json"
    stamp = target / "functions.key"
    sources = [executable, Path(disasm32.__file__), Path(__file__)]
    key = hashlib.sha256("".join(map(unpack.sha256, sources)).encode() + repr(sorted(entries)).encode()).hexdigest()
    if catalog.exists() and stamp.exists() and stamp.read_text() == key:
        return catalog
    seeds.write_text(json.dumps(sorted(entries)))
    disasm32.main([str(executable), "--output", str(catalog), "--seed-functions", str(seeds)])
    stamp.write_text(key)
    return catalog


def write_tables(source, entries):
    with open(source / "recomp_funcs.h", "w", newline="\n") as f:
        f.write("#pragma once\n\n")
        f.writelines(f"void sub_{a:08X}(void);\n" for a in entries)
    with open(source / "recomp_dispatch.c", "w", newline="\n") as f:
        f.write('#include "recomp_types.h"\n#include "recomp_funcs.h"\n\n')
        f.write("const recomp_dispatch_entry_t recomp_dispatch_table[] = {\n")
        f.writelines(f"    {{ 0x{a:08X}u, sub_{a:08X} }},\n" for a in entries)
        f.write(f"}};\n\nconst uint32_t recomp_dispatch_count = {len(entries)};\n")


def classify_gap(data, code_start, code_end):
    if not data.strip(b"\xCC\x90\x00"):
        return "padding"
    for alignment in range(4):
        pointers = sum(code_start <= value < code_end
                       for (value,) in struct.iter_unpack("<I", data[alignment:alignment + (len(data) - alignment) // 4 * 4]))
        if pointers >= 2:
            return "table"
    return "code"


def find_gaps(executable, source, minimum=16):
    info = analyze_pe(str(executable))
    section = next(s for s in info.sections if s.name == ".text")
    start = info.image_base + section.virtual_address
    code = executable.read_bytes()[section.raw_offset:section.raw_offset + section.raw_size]
    pattern = re.compile(r"/\* 0x([0-9A-F]{8}): ")
    lifted = sorted({int(m, 16) for p in source.glob("recomp_[0-9]*.c") for m in pattern.findall(p.read_text())})
    decoder = Cs(CS_ARCH_X86, CS_MODE_32)
    gaps = []
    for address, following in zip(lifted, lifted[1:] + [info.code_end]):
        if following - address < minimum:
            continue
        size = next(decoder.disasm(code[address - start:address - start + 15], address, 1)).size
        gap = address + size
        if following - gap >= minimum:
            kind = classify_gap(code[gap - start:following - start], info.code_start, info.code_end)
            gaps.append({"address": f"0x{gap:08X}", "bytes": following - gap, "kind": kind})
    return len(lifted), gaps


def lift(engine, form, orig, gen, config):
    engines, _ = unpack.load_config(config)
    if engine not in engines:
        raise LiftError(f"unknown engine {engine}, known: {', '.join(engines)}")
    executable = find_executable(engine, form, orig, config)
    found, found_form = unpack.identify_exe(unpack.sha256(executable), engines)
    if (found, found_form) != (engine, form):
        raise LiftError(f"{executable} is {found} ({found_form})")
    target = gen / engine.removeprefix("engine-")
    target.mkdir(parents=True, exist_ok=True)
    entries = {int(engines[engine]["entry_point"], 16)} | {int(e, 16) for e in engines[engine]["extra_entries"]}
    started = time.time()
    catalog = make_catalog(executable, target, entries)
    print(f"catalog ready after {time.time() - started:.0f} s")
    source = target / "src"
    stats, lifted = drive32.lift_image(str(executable), str(catalog), str(source), seeds=entries)
    write_tables(source, lifted)
    instructions, gaps = find_gaps(executable, source)
    report = {"engine": engine, "form": form, "functions": len(lifted), "instructions": instructions,
              "errors": stats["errors"], "no_terminator": stats["no_terminator"],
              "unimplemented": stats["unimplemented"], "gaps": gaps}
    (target / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print(f"done after {time.time() - started:.0f} s")
    return report


def main():
    parser = argparse.ArgumentParser(description="Translate the executable of one engine build to C.")
    parser.add_argument("engine", nargs="?", default=DEFAULT_ENGINE, help="for example 2007-12")
    parser.add_argument("--form", choices=("cd", "patched"), default="cd")
    parser.add_argument("--orig", type=Path, default=ROOT / "orig")
    parser.add_argument("--gen", type=Path, default=ROOT / "gen")
    parser.add_argument("--config", type=Path, default=ROOT / "config")
    arguments = parser.parse_args()
    try:
        report = lift("engine-" + arguments.engine.removeprefix("engine-"), arguments.form, arguments.orig,
                      arguments.gen, arguments.config)
    except (LiftError, unpack.UnpackError) as error:
        print(f"failed: {error}")
        return 1
    print(f"{report['functions']} functions, {report['instructions']} instructions, {report['errors']} errors, "
          f"not translated: {report['unimplemented'] or 'none'}")
    for gap in report["gaps"]:
        if gap["kind"] == "code":
            print(f"  code that nothing refers to: {gap['address']}, {gap['bytes']} bytes")
    return 1 if report["errors"] or report["unimplemented"] else 0


if __name__ == "__main__":
    sys.exit(main())
