"""Names the places a 64-bit test run was at, for the script command `profile`.

    python tools/places.py build/play/NAME/log.txt.places

The names come from the map file the linker writes next to each program."""
import argparse
import bisect
import collections
import re
from pathlib import Path


def read_map(path):
    found = {}
    for line in path.open(encoding="utf-8", errors="replace"):
        match = re.match(r"([0-9a-f]{8}) [0-9a-f]{8} +0 {17}(\S+)$", line)
        if match and not match[2].startswith("."):
            found.setdefault(int(match[1], 16), match[2])
    return sorted(found), found


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("places", type=Path)
    parser.add_argument("--rows", type=int, default=40)
    arguments = parser.parse_args()
    modules, names, outside, maps = collections.Counter(), collections.Counter(), collections.Counter(), {}
    lines = arguments.places.read_text(encoding="utf-8", errors="replace").splitlines()
    for line in lines:
        module, at, caller = line.split("\t")
        module = Path(module)
        modules[module.name] += 1
        if module not in maps:
            maps[module] = read_map(module.with_suffix(".map")) if module.with_suffix(".map").exists() else None
        if maps[module]:
            starts, found = maps[module]
            place = bisect.bisect_right(starts, int(at, 16)) - 1
            names[found[starts[place]]] += 1
        elif int(caller, 16):
            starts, found = next((entry for entry in maps.values() if entry), ([0], {0: "?"}))
            outside[f"{module.name} for {found[starts[bisect.bisect_right(starts, int(caller, 16)) - 1]]}"] += 1
    print(len(lines), "samples")
    for counter, rows in (modules, 8), (names, arguments.rows), (outside, arguments.rows):
        for name, count in counter.most_common(rows):
            print(f"{100 * count / len(lines):6.1f} %  {name}")
        print()


if __name__ == "__main__":
    main()
