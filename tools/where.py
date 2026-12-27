import argparse
import bisect
import re
from pathlib import Path


def read_map(path):
    places = {}
    for line in path.read_text(errors="replace").splitlines():
        found = re.match(r"([0-9a-f]{8}) [0-9a-f]{8} +0 {17}(\S+)$", line)
        if found:
            places[int(found[1], 16)] = found[2]
    return places


def main():
    parser = argparse.ArgumentParser(description="name the functions of our program in a crash report")
    parser.add_argument("report", type=Path)
    parser.add_argument("map", type=Path, help="the .map file of the same build, next to the program")
    options = parser.parse_args()
    places = read_map(options.map)
    order = sorted(places)
    for line in options.report.read_text(errors="replace").splitlines():
        found = re.match(r"[0-9A-F]{8,}  season-riders-\S+\+([0-9A-F]+)$", line)
        if found:
            address = int(found[1], 16)
            start = order[bisect.bisect_right(order, address) - 1]
            line += f"  {places[start]}+{address - start:X}"
        print(line)


if __name__ == "__main__":
    main()
