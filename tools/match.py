import argparse
import collections
import difflib
import json
import re
from pathlib import Path

import capstone
import pefile

ROOT = Path(__file__).resolve().parent.parent
GAMES = {"2007-12": "autumn", "2008-06": "winter", "2008-11": "summer"}
NUMBER = re.compile(r"0x[0-9a-f]+|\b\d+\b")
LEAST_INSTRUCTIONS = 6
LEAST_LIKENESS = 0.6
MOST_METHODS = 200


class Program:
    def __init__(self, engine):
        self.engine = engine
        folder = ROOT / "orig" / GAMES[engine]
        image = pefile.PE(str(folder / "PXStudioEngine.exe"))
        self.base = image.OPTIONAL_HEADER.ImageBase
        self.end = self.base + image.OPTIONAL_HEADER.SizeOfImage
        self.memory = image.get_memory_mapped_image()
        text = image.sections[0]
        self.code_end = self.base + text.VirtualAddress + text.Misc_VirtualSize
        functions = json.loads((ROOT / "gen" / engine / "functions.json").read_text())["functions"]
        self.functions = {f["address"]: f["end"] for f in functions if f["entry_kind"] == "start"}
        self.cache = {}
        self.decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)

    def lines(self, address):
        if address not in self.cache:
            code = self.memory[address - self.base:self.functions[address] - self.base]
            self.cache[address] = [(a, f"{name} {text}") for a, _, name, text in self.decoder.disasm_lite(bytes(code), address)]
        return self.cache[address]

    def shape(self, line):
        return NUMBER.sub(lambda found: "A" if self.base <= int(found.group(), 0) < self.end else found.group(), line)

    def shapes(self, address):
        return tuple(self.shape(line) for _, line in self.lines(address))

    def addresses(self, line):
        values = [int(found, 0) for found in NUMBER.findall(line)]
        return [value for value in values if self.base <= value < self.end]


def unique_shapes(program):
    found = collections.defaultdict(list)
    for address in program.functions:
        shape = program.shapes(address)
        if len(shape) >= LEAST_INSTRUCTIONS:
            found[shape].append(address)
    return {shape: places[0] for shape, places in found.items() if len(places) == 1}


def aligned(old, new, a, b):
    first, second = old.lines(a), new.lines(b)
    names = [[line.split()[0] for _, line in lines] for lines in (first, second)]
    for block in difflib.SequenceMatcher(None, *names, autojunk=False).get_matching_blocks():
        for i in range(block.size):
            yield first[block.a + i][1], second[block.b + i][1]


def table(program, address):
    place = address - program.base
    entries = []
    while program.code_end <= address and place + 4 <= len(program.memory) and len(entries) < MOST_METHODS:
        value = int.from_bytes(program.memory[place:place + 4], "little")
        if value not in program.functions:
            break
        entries.append(value)
        place += 4
    return entries


def likeness(old, new, a, b):
    names = [[line.split()[0] for _, line in lines] for lines in (old.lines(a), new.lines(b))]
    return difflib.SequenceMatcher(None, *names, autojunk=False).ratio()


def match(old, new):
    first, second = unique_shapes(old), unique_shapes(new)
    pairs = {first[shape]: second[shape] for shape in first.keys() & second.keys()}
    taken = set(pairs.values())
    votes = collections.defaultdict(collections.Counter)
    waiting = list(pairs)
    tables = set()

    def suggest(p, q):
        votes[p][q] += 1
        if p in old.functions and q in new.functions and p not in pairs and q not in taken and likeness(old, new, p, q) >= LEAST_LIKENESS:
            pairs[p] = q
            taken.add(q)
            waiting.append(p)

    while waiting:
        a = waiting.pop()
        for x, y in aligned(old, new, a, pairs[a]):
            for p, q in zip(old.addresses(x), new.addresses(y)):
                suggest(p, q)
                if (p, q) not in tables:
                    tables.add((p, q))
                    methods = table(old, p), table(new, q)
                    if len(methods[0]) == len(methods[1]):
                        for m, n in zip(*methods):
                            suggest(m, n)
    return pairs, votes


def offsets(old, new, a, b):
    changes = collections.Counter()
    for x, y in aligned(old, new, a, b):
        p, q = (re.findall(r"\[(\w+) ([+-]) (0x[0-9a-f]+)\]", line) for line in (x, y))
        if len(p) == len(q) == 1 and p[0][0] not in ("esp", "ebp"):
            changes[(p[0][2], q[0][2])] += 1
    return changes


def main():
    parser = argparse.ArgumentParser(description="find the functions and data of one engine build in another one")
    parser.add_argument("new", choices=GAMES)
    parser.add_argument("--old", choices=GAMES, default="2007-12")
    parser.add_argument("--offsets", action="store_true", help="print which distances inside objects moved")
    parser.add_argument("addresses", nargs="*", help="addresses of the old build, without them all of its config")
    options = parser.parse_args()
    old, new = Program(options.old), Program(options.new)
    pairs, votes = match(old, new)
    print(f"{len(pairs)} of {len(old.functions)} functions found")
    config = json.loads((ROOT / "config" / f"engine-{options.old}.json").read_text())
    wanted = {address: int(address, 0) for address in options.addresses} or \
        {name: int(place, 0) for part in ("addresses", "hooks") for name, place in config[part].items()}
    for name, place in wanted.items():
        found = votes[place].most_common(3)
        text = f"0x{pairs[place]:08X}, {likeness(old, new, place, pairs[place]):.2f} alike" if place in pairs else ""
        print(f"{name:16} 0x{place:08X} -> {text or 'not as a function'}; seen " + ", ".join(f"0x{q:08X} {n}x" for q, n in found))
    if options.offsets:
        total = collections.defaultdict(collections.Counter)
        for a, b in pairs.items():
            for (p, q), count in offsets(old, new, a, b).items():
                total[p][q] += count
        for p in sorted(total, key=lambda text: int(text, 0)):
            best, count = total[p].most_common(1)[0]
            if best != p and count > 1:
                print(f"offset {p} -> {best} {count}x, unchanged {total[p][p]}x")


if __name__ == "__main__":
    main()
