import argparse
import csv
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TARGET = ROOT / "runtime" / "known_ways.h"
FIELDS = ("format", "fill", "cull", "tests", "writes", "compares", "blends", "from", "to", "stride", "type", "kind", "depth", "variant", "shown")
HEAD = """#ifndef SR_KNOWN_WAYS_H
#define SR_KNOWN_WAYS_H

#include <stdint.h>

typedef struct {
    uint32_t format;
    uint8_t fill, cull, tests, writes, compares, blends, from, to, stride, type, kind, depth, variant, shown;
} known_way_t;

static const known_way_t known_ways[] = {
"""


def forget_unused(way):
    named = dict(zip(FIELDS, way))
    if not named["blends"]:
        named |= {"from": 2, "to": 1}
    if not named["tests"]:
        named["compares"] = 8
    return tuple(named.values())


def read_known():
    if not TARGET.exists():
        return set()
    lines = TARGET.read_text(encoding="utf-8").splitlines()
    return {forget_unused(int(part) for part in line.strip(" {},").split(",")) for line in lines if line.startswith("    {")}


def read_record(path):
    with open(path, newline="", encoding="utf-8") as file:
        rows = [{name: int(value) for name, value in row.items()} for row in csv.DictReader(file)]
    if not any(row["samples"] > 1 for row in rows):
        raise SystemExit(f"{path}: record with smooth edges, or nobody can tell the picture of the window from others")
    return {forget_unused(int(row["samples"] > 1) if name == "shown" else row[name] for name in FIELDS) for row in rows}


def main():
    parser = argparse.ArgumentParser(description="Add the ways to draw that test runs recorded with the script command 'ways' to runtime/known_ways.h.")
    parser.add_argument("records", type=Path, nargs="+")
    parser.add_argument("--fresh", action="store_true", help="forget the ways that are in the file now")
    arguments = parser.parse_args()
    known = set() if arguments.fresh else read_known()
    before = len(known)
    for path in arguments.records:
        known |= read_record(path)
    text = HEAD + "".join(f"    {{{', '.join(map(str, way))}}},\n" for way in sorted(known, key=lambda way: (way[-2], way))) + "};\n\n#endif\n"
    TARGET.write_text(text, encoding="utf-8", newline="\n")
    print(f"{len(known)} ways, {len(known) - before} new, {sum(way[-2] == 0 for way in known)} of them without effects")


if __name__ == "__main__":
    main()
