import argparse
import concurrent.futures
import contextlib
import hashlib
import json
import re
import struct
import sys
import time
from pathlib import Path

from capstone import CS_ARCH_X86, CS_MODE_32, Cs

import toolkit

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_ENGINE = "2007-12"
ADDRESSES = ("fullscreen", "engine_object", "find_object", "copy_object", "run_script", "assign_text", "horse_obeys", "facing",
             "vector_angle", "camera_angle", "quest_text", "quest_windows", "fill_text", "resources", "load_font", "load_texts", "pointer",
             "pointer_base", "pointer_area", "modal_window", "hovered", "carried", "screen_size", "renderer")
OFFSETS = ("buffer_vertices", "skin_source", "skin_vertices", "loaded_message", "texture_image", "camera_follows", "missing_messages")
HOOKS = ("animate", "action_value", "action_pressed", "action_released", "horse_input",
         "walk_input", "pointer_shown", "draw_picture", "draw_entry", "find_object", "run_script", "draw_text", "measure_line",
         "measure_text", "quest_message", "thing_state", "take_item", "quest_gone", "step_world", "collide_two", "collide_all", "multiply", "transform", "distance", "insert_sorted", "view_limits")

sys.path[:0] = [str(toolkit.folder() / "tools" / name) for name in ("pe", "disasm", "lift")]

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


def drop_tables(catalog, tables):
    content = json.loads(catalog.read_text())
    content["functions"] = [function for function in content["functions"] if function["address"] not in tables]
    catalog.write_text(json.dumps(content))


def make_catalog(executable, target, entries, tables=()):
    seeds = target / "seeds.json"
    catalog = target / "functions.json"
    stamp = target / "functions.key"
    sources = [executable, Path(disasm32.__file__)]
    key = hashlib.sha256("".join(map(unpack.sha256, sources)).encode() + repr((sorted(entries), sorted(tables))).encode()).hexdigest()
    if catalog.exists() and stamp.exists() and stamp.read_text() == key:
        return catalog
    seeds.write_text(json.dumps(sorted(entries)))
    disasm32.main([str(executable), "--output", str(catalog), "--seed-functions", str(seeds)])
    drop_tables(catalog, tables)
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


def lifted_addresses(source, size_at):
    token = re.compile(r"/\* 0x([0-9A-F]{8}): |^L_([0-9A-F]{8}):|(_itail_tgt = \(uint32_t\)\()", re.MULTILINE)
    lifted = set()
    for path in source.glob("recomp_[0-9]*.c"):
        previous = following = None
        for instruction, label, jump in token.findall(path.read_text()):
            if instruction:
                previous = int(instruction, 16)
                following = None
                lifted.add(previous)
            elif label:
                following = int(label, 16)
            elif following is not None:
                lifted.add(following)
            elif previous is not None:
                lifted.add(previous + size_at(previous))
    return sorted(lifted)


def find_gaps(executable, source, minimum=16):
    info = analyze_pe(str(executable))
    section = next(s for s in info.sections if s.name == ".text")
    start = info.image_base + section.virtual_address
    code = executable.read_bytes()[section.raw_offset:section.raw_offset + section.raw_size]
    decoder = Cs(CS_ARCH_X86, CS_MODE_32)

    def size_at(address):
        instruction = next(decoder.disasm(code[address - start:address - start + 15], address, 1), None)
        return instruction.size if instruction else 1

    lifted = lifted_addresses(source, size_at)
    gaps = []
    for address, following in zip(lifted, lifted[1:] + [info.code_end]):
        gap = address + size_at(address)
        if following - gap >= minimum:
            kind = classify_gap(code[gap - start:following - start], info.code_start, info.code_end)
            gaps.append({"address": f"0x{gap:08X}", "bytes": following - gap, "kind": kind})
    return len(lifted), gaps


ROUNDED = re.compile(r"^(\s*(?:\{ double _v = fp_pop\(\); )?_ST\(0\) = )FP_PC(\(.*\);(?: \})? /\*)")
STORED = re.compile(r"^\s*\{ float _v = \(float\)fp_pop\(\); \*\(float\*\)ADDR\(")
NOT_BETWEEN = re.compile(r"_ST\(|fp_|goto|return|sub_|CALL|\bif\b|switch|:\s*(?:/\*.*)?$|^\}")


def drop_double_rounding(text):
    lines, dropped = text.split("\n"), 0
    for number, line in enumerate(lines):
        rounded = ROUNDED.match(line)
        if not rounded:
            continue
        following = number + 1
        while following < len(lines) and not NOT_BETWEEN.search(lines[following]):
            following += 1
        if following < len(lines) and STORED.match(lines[following]):
            lines[number] = ROUNDED.sub(r"\1\2", line)
            dropped += 1
    return "\n".join(lines), dropped


def round_once(source):
    total = 0
    for path in source.glob("recomp_[0-9]*.c"):
        text, dropped = drop_double_rounding(path.read_text())
        if dropped:
            path.write_text(text, newline="\n")
        total += dropped
    return total


def install_hooks(source, hooks):
    unknown = set(hooks) - set(HOOKS)
    if unknown:
        raise LiftError(f"unknown hooks in the config: {', '.join(sorted(unknown))}")
    functions = {name: f"sub_{int(address, 16):08X}" for name, address in hooks.items()}
    missing = set(functions.values())
    for path in source.glob("recomp_[0-9]*.c"):
        text = path.read_text()
        for name, function in functions.items():
            text, renamed = re.subn(rf"^void {function}\(void\) \{{", f"void lifted_{name}_body(void) {{", text,
                                    flags=re.MULTILINE)
            text = re.sub(rf"(g_alias_entry = 0x[0-9A-F]+u; ){function}\(\);", rf"\1lifted_{name}_body();", text)
            if renamed:
                missing.discard(function)
        path.write_text(text, newline="\n")
    if missing:
        raise LiftError(f"functions to replace are not in the translation: {', '.join(sorted(missing))}")
    with open(source / "recomp_funcs.h", "a", newline="\n") as f:
        f.writelines(f"void lifted_{name}_body(void);\n" for name in functions)
    lines = ['#include "hooks.h"', '#include "recomp_funcs.h"', ""]
    for name in HOOKS:
        lines.append(f"const recomp_func_t lifted_{name} = {f'lifted_{name}_body' if name in functions else '0'};")
        lines.append(f"const uint32_t address_{name} = {hooks.get(name, '0')};")
        if name in functions:
            lines.append(f"void {functions[name]}(void) {{ hook_{name}(); }}")
    (source / "hooks.c").write_text("\n".join(lines) + "\n", newline="\n")


def write_engine_info(source, engine, form, data):
    digest = ", ".join(f"0x{byte:02x}" for byte in bytes.fromhex(data["exe_sha256"][form]))
    name = unpack.EXE if form == "cd" else unpack.PATCHED_EXE
    places = data["addresses"] | data.get("offsets", {})
    addresses = "\n".join(f"    .{field} = {places.get(field, '0')}," for field in ADDRESSES + OFFSETS)
    (source / "engine_info.c").write_text(f'''#include "engine_info.h"

const engine_info_t engine_info = {{
    .engine = "{engine.removeprefix("engine-")}",
    .form = "{form}",
    .exe_name = "{name}",
    .exe_sha256 = {{{digest}}},
    .image_base = {data["image_base"]},
    .entry_point = {data["entry_point"]},
{addresses}
}};
''', encoding="utf-8")


def target_folder(gen, engine, form):
    return gen / (engine.removeprefix("engine-") + ("-patched" if form == "patched" else ""))


def lift(engine, form, orig, gen, config):
    engines, _ = unpack.load_config(config)
    if engine not in engines:
        raise LiftError(f"unknown engine {engine}, known: {', '.join(engines)}")
    executable = find_executable(engine, form, orig, config)
    found, found_form = unpack.identify_exe(unpack.sha256(executable), engines)
    if (found, found_form) != (engine, form):
        raise LiftError(f"{executable} is {found} ({found_form})")
    target = target_folder(gen, engine, form)
    target.mkdir(parents=True, exist_ok=True)
    entries = {int(engines[engine]["entry_point"], 16)} | {int(e, 16) for e in engines[engine]["extra_entries"]}
    started = time.time()
    tables = {int(address, 16) for address in engines[engine].get("tables", ())}
    catalog = make_catalog(executable, target, entries, tables)
    source = target / "src"
    stats, lifted = drive32.lift_image(str(executable), str(catalog), str(source), seeds=entries)
    write_tables(source, lifted)
    write_engine_info(source, engine, form, engines[engine])
    rounded_by_store = round_once(source)
    install_hooks(source, engines[engine]["hooks"])
    instructions, gaps = find_gaps(executable, source)
    report = {"engine": engine, "form": form, "functions": len(lifted), "instructions": instructions,
              "errors": stats["errors"], "no_terminator": stats["no_terminator"], "seconds": round(time.time() - started),
              "rounded_by_store": rounded_by_store,
              "unimplemented": stats["unimplemented"], "gaps": gaps}
    (target / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    return report


def run(engine, form, orig, gen, config):
    log = target_folder(gen, engine, form).with_suffix(".log")
    log.parent.mkdir(parents=True, exist_ok=True)
    with open(log, "w", encoding="utf-8") as f, contextlib.redirect_stdout(f):
        try:
            return lift(engine, form, orig, gen, config), None
        except (LiftError, unpack.UnpackError) as error:
            return None, str(error)


def describe(report):
    lines = [f"{report['engine']} {report['form']}: {report['functions']} functions, {report['instructions']} "
             f"instructions, {report['errors']} errors, not translated: {report['unimplemented'] or 'none'}, "
             f"{report['seconds']} s"]
    lines += [f"  code that nothing refers to: {gap['address']}, {gap['bytes']} bytes"
              for gap in report["gaps"] if gap["kind"] == "code"]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description="Translate the executable of one engine build to C.")
    parser.add_argument("engine", nargs="?", default=DEFAULT_ENGINE, help="for example 2007-12")
    parser.add_argument("--form", choices=("cd", "patched"), help="default: both, if both are in orig/")
    parser.add_argument("--orig", type=Path, default=ROOT / "orig")
    parser.add_argument("--gen", type=Path, default=ROOT / "gen")
    parser.add_argument("--config", type=Path, default=ROOT / "config")
    arguments = parser.parse_args()
    engine = "engine-" + arguments.engine.removeprefix("engine-")
    forms = [arguments.form] if arguments.form else []
    for form in () if forms else ("cd", "patched"):
        with contextlib.suppress(LiftError):
            find_executable(engine, form, arguments.orig, arguments.config)
            forms.append(form)
    if not forms:
        print(f"failed: no executable of {engine} in {arguments.orig}, run tools/unpack.py first")
        return 1
    failed = False
    with concurrent.futures.ProcessPoolExecutor(len(forms)) as pool:
        jobs = [pool.submit(run, engine, form, arguments.orig, arguments.gen, arguments.config) for form in forms]
        for job in jobs:
            report, error = job.result()
            print(describe(report) if report else f"failed: {error}")
            failed |= not report or bool(report["errors"] or report["unimplemented"])
    return failed


if __name__ == "__main__":
    sys.exit(main())
