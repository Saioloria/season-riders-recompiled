import argparse
import collections
import concurrent.futures
import json
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import box
import toolkit

ROOT = Path(__file__).resolve().parent.parent
PCRECOMP = toolkit.folder()
sys.path[:0] = [str(PCRECOMP), str(PCRECOMP / "tools" / "pe")]

import unpack

MSYS2_GCC = Path("C:/msys64/ucrt64/bin/gcc.exe")
FLAGS = {"CF", "PF", "AF", "ZF", "SF", "OF"}
STATUS_WORD_NOISE = 0x38FF
FINE = {"same", "flags", "status word", "fragment", "needs runtime", "full x87 stack", "known"}


def find_compiler():
    compiler = os.environ.get("RECOMP_CC") or shutil.which("gcc")
    if not compiler and MSYS2_GCC.exists():
        compiler = str(MSYS2_GCC)
    if not compiler and sys.platform == "linux" and box.find_engine() and not os.environ.get(box.INSIDE):
        print("no GCC found, comparing in a container", flush=True)
        sys.exit(subprocess.run([*box.prefix(), "python3", *sys.argv]).returncode)
    if not compiler:
        sys.exit("no 64-bit GCC found, install MSYS2 with mingw-w64-ucrt-x86_64-gcc or set RECOMP_CC")
    os.environ["RECOMP_CC"] = compiler
    os.environ["PATH"] = str(Path(compiler).parent) + os.pathsep + os.environ["PATH"]


CONTROL_WORDS = {24: 0x007F, 53: 0x027F}


def start_worker(executable, source, seed, cases, precision):
    global STATE, CODE, DEFINITIONS
    from tools.lift import difftest
    difftest.FPU_CONTROL_WORD = CONTROL_WORDS[precision]
    DEFINITIONS = ["RECOMP_LOCAL_REGS", "RECOMP_X87_RING", "RECOMP_X87_LOCAL", "RECOMP_X87_PC", f"RECOMP_FPU_CW={CONTROL_WORDS[precision]:#x}"]
    from pe_analyze import analyze_pe
    info = analyze_pe(str(executable))
    CODE = info.code_start, info.code_end
    base, image = difftest.pe_image(str(executable))
    STATE = (difftest, base, image, difftest.gen_bodies(str(source)), difftest.fn_cases(seed, cases),
             str((Path(source) / "recomp_funcs.h").resolve()))


def is_code(address):
    start, end = CODE
    return start <= address < end


def is_nan(value):
    return value & 0x7F800000 == 0x7F800000 and value & 0x007FFFFF != 0


def original_byte(difftest, base, image, case, address):
    for start, data in ((base, image), (difftest.FN_SCRATCH, case["heap"]), (difftest.FN_STACK, case["stack"])):
        if start <= address < start + len(data):
            return data[address - start]
    return None


def complete_words(difftest, base, image, case, lifted, real):
    words = {address & ~3 for run in (lifted, real) for address in run.get("mem", ())}
    for run in (lifted, real):
        for address in (word + i for word in words for i in range(4)):
            if "mem" in run and address not in run["mem"]:
                run["mem"][address] = original_byte(difftest, base, image, case, address)


def same_nan(difftest, name, lifted, cpu):
    return name in difftest.REGS and is_nan(int(lifted, 16)) and is_nan(int(cpu, 16))


def compare(address, cases):
    difftest, base, image, bodies, _, header = STATE
    body = bodies[address]
    folder = tempfile.mkdtemp(prefix="check-lift-")
    try:
        instructions = difftest.body_insns(body)
        real = [difftest.uc_function(base, image, address, instructions, case) for case in cases]
        program = difftest.build_harness(body, f"sub_{address:08X}", folder, DEFINITIONS, header, base,
                                         len(image))
        lifted = difftest.run_harness(program, folder, image, cases, [r["stop"] in ("fault", "hang") for r in real])
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    failures = {}
    for index, (case, cpu) in enumerate(zip(cases, real)):
        run = lifted.get(index, {"stop": "missing"})
        complete_words(difftest, base, image, case, run, cpu)
        fields = [field for field in difftest.fn_diff(run, cpu) if not same_nan(difftest, *field)]
        if fields:
            failures[index] = fields
    return failures


def check(address):
    cases = STATE[4]
    if address not in STATE[3]:
        return address, "missing", 0, len(cases), ""
    try:
        failures = compare(address, cases)
        if not failures:
            return address, "same", 0, len(cases), ""
        status = classify([field for fields in failures.values() for field in fields], STATE[3][address], is_code)
        if status == "different" and not compare(address, [{**case, "depth": 0, "st0": 0.0} for case in cases]):
            status = "full x87 stack"
    except (SystemExit, Exception) as error:
        return address, "error", 0, len(cases), f"{type(error).__name__}: {str(error)[-400:]}\n"
    text = "".join(f"  case {index}: {name} lifted {lifted} cpu {cpu}\n"
                   for index, fields in failures.items() for name, lifted, cpu in fields[:12])
    return address, status, len(failures), len(cases), text


def classify(differences, body, is_code):
    serious = [field for field in differences if field[0] not in FLAGS]
    if not serious:
        return "flags"
    if any(name == "stop" and lifted == "FFFFFFFF" for name, lifted, _ in serious):
        return "needs runtime"
    if all(name == "stop" and lifted == "ret" and re.fullmatch("[0-9A-F]{8}", cpu) and not is_code(int(cpu, 16))
           for name, lifted, cpu in serious):
        return "fragment"
    if "fnstsw" in body and all(name == "eax" and (int(lifted, 16) ^ int(cpu, 16)) & ~STATUS_WORD_NOISE == 0
                                for name, lifted, cpu in serious):
        return "status word"
    return "different"


def find_stubs(source):
    pattern = re.compile(r"^void sub_([0-9A-F]{8})\(void\) \{ g_alias_entry = ", re.MULTILINE)
    return {int(m, 16) for path in source.glob("recomp_[0-9]*.c") for m in pattern.findall(path.read_text())}


def main():
    parser = argparse.ArgumentParser(description="Compare translated functions with an emulated x86 CPU.")
    parser.add_argument("addresses", nargs="*", type=lambda text: int(text, 16))
    parser.add_argument("--engine", default="2007-12")
    parser.add_argument("--executable", type=Path, help="default: the CD form from orig/")
    parser.add_argument("--gen", type=Path, default=ROOT / "gen")
    parser.add_argument("--sample", type=int, default=300, help="number of random functions")
    parser.add_argument("--cases", type=int, default=30)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--precision", type=int, choices=CONTROL_WORDS, default=24,
                        help="bits the FPU calculates with, the game runs with 24")
    parser.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) - 4))
    arguments = parser.parse_args()
    find_compiler()
    target = arguments.gen / arguments.engine
    executable = arguments.executable
    engines, games = unpack.load_config(ROOT / "config")
    engine = engines[f"engine-{arguments.engine}"]
    if not executable:
        executable = next(ROOT / "orig" / game / unpack.EXE for game, data in games.items()
                          if data["engine"] == f"engine-{arguments.engine}")
    addresses = arguments.addresses
    if not addresses:
        functions = json.loads((target / "functions.json").read_text())["functions"]
        starts = sorted(f["address"] for f in functions if f["entry_kind"] == "start")
        stubs = find_stubs(target / "src")
        ours = {int(address, 16) for address in engine["hooks"].values()}
        starts = [address for address in starts if address not in stubs and address not in ours]
        addresses = random.Random(arguments.seed).sample(starts, min(arguments.sample, len(starts)))
    with concurrent.futures.ProcessPoolExecutor(
            arguments.jobs, initializer=start_worker,
            initargs=(executable, target / "src", arguments.seed, arguments.cases, arguments.precision)) as pool:
        results = sorted(pool.map(check, addresses))
    known = {int(address, 16) for address in engine["known_differences"]}
    results = [(address, "known" if status == "different" and address in known else status, *rest)
               for address, status, *rest in results]
    counts = collections.Counter(status for _, status, *_ in results)
    log = target / "check.log"
    log.write_text("".join(f"== {a:08X} {status} {bad}/{count}\n{text}" for a, status, bad, count, text in results
                           if status != "same"), encoding="utf-8")
    print(f"{len(results)} functions, {arguments.cases} cases each, seed {arguments.seed}, {arguments.precision} bits: "
          + ", ".join(f"{count} {status}" for status, count in sorted(counts.items())))
    for address, status, bad, count, _ in results:
        if status not in FINE:
            print(f"  {status} {address:08X} {bad}/{count}")
    print(f"details: {log}")
    return 1 if counts["different"] or counts["error"] or counts["missing"] else 0


if __name__ == "__main__":
    sys.exit(main())
