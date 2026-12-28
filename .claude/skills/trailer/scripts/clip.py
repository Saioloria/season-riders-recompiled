"""Make one clip out of the single pictures of a hidden run, and a sheet to look at.

python .claude/skills/trailer/scripts/clip.py build/film/NAME/shots build/film/NAME/clips/launcher.mp4
python .claude/skills/trailer/scripts/clip.py FOLDER OUT.mp4 --rate 240 --plays 60    a run with 240 frames a second at a quarter of the speed
python .claude/skills/trailer/scripts/clip.py FOLDER OUT.mp4 --keep                   leave the pictures where they are

It takes film-0000.bmp and so on. The pictures are deleted only after the clip holds every one of them. Needs ffmpeg and ffprobe.
"""
import argparse
import re
import shutil
import subprocess
import sys
from pathlib import Path

SHEET = 16
NUMBER = re.compile(r"(.*?)(\d+)$")


def pictures_in(folder, name):
    found = sorted((int(NUMBER.match(path.stem)[2]), path) for path in folder.glob(f"{name}*") if NUMBER.match(path.stem) and path.suffix.lower() in (".bmp", ".png"))
    if not found:
        sys.exit(f"no pictures {name}0000 and so on in {folder}")
    numbers = [number for number, _ in found]
    missing = sorted(set(range(numbers[0], numbers[-1] + 1)) - set(numbers))
    if missing:
        sys.exit(f"{len(missing)} pictures are missing, the first is number {missing[0]}")
    if len({path.suffix for _, path in found}) > 1:
        sys.exit("BMP and PNG are mixed, film again into an empty folder")
    if found[0][1].suffix.lower() == ".bmp" and len({path.stat().st_size for _, path in found}) > 1:
        sys.exit("the pictures do not all have the same size: one was not finished, or the window changed its size")
    return numbers[0], [path for _, path in found]


def ffmpeg(*arguments):
    subprocess.run(["ffmpeg", "-y", "-v", "error", *map(str, arguments)], check=True)


def count_frames(path):
    command = ["ffprobe", "-v", "error", "-select_streams", "v:0", "-count_packets", "-show_entries", "stream=nb_read_packets,width,height", "-of", "csv=p=0", str(path)]
    width, height, frames = map(int, subprocess.run(command, capture_output=True, text=True, check=True).stdout.strip().strip(",").split(","))
    return width, height, frames


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=Path)
    parser.add_argument("target", type=Path)
    parser.add_argument("--name", default="film-", help="how the names of the pictures begin")
    parser.add_argument("--rate", type=int, default=60, help="frames a second of the run")
    parser.add_argument("--plays", type=int, help="frames a second of the clip, the same as --rate without it")
    parser.add_argument("--keep", action="store_true", help="do not delete the pictures")
    arguments = parser.parse_args()
    if not shutil.which("ffmpeg") or not shutil.which("ffprobe"):
        sys.exit("ffmpeg and ffprobe are not there")
    first, pictures = pictures_in(arguments.folder, arguments.name)
    digits = len(NUMBER.match(pictures[0].stem)[2])
    pattern = arguments.folder / f"{NUMBER.match(pictures[0].stem)[1]}%0{digits}d{pictures[0].suffix}"
    plays = arguments.plays or arguments.rate
    arguments.target.parent.mkdir(parents=True, exist_ok=True)
    ffmpeg("-framerate", plays, "-start_number", first, "-i", pattern, "-an", "-c:v", "libx264", "-preset", "veryfast", "-crf", 9, "-g", 20, "-threads", 2, "-pix_fmt", "yuv444p",
           "-vf", "scale=out_color_matrix=bt709:out_range=tv", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", arguments.target)
    width, height, frames = count_frames(arguments.target)
    if frames != len(pictures):
        sys.exit(f"the clip holds {frames} of {len(pictures)} pictures, nothing was deleted")
    step = max(1, frames // SHEET)
    sheet = arguments.target.with_suffix(".jpg")
    ffmpeg("-i", arguments.target, "-vf", f"select='not(mod(n,{step}))',scale=480:-2,tile=4x4", "-frames:v", 1, "-q:v", 4, sheet)
    if not arguments.keep:
        for path in pictures:
            path.unlink()
    slower = f", {arguments.rate / plays:g} times slower than it was" if plays != arguments.rate else ""
    print(f"{arguments.target}: {width}x{height}, {frames} frames, {frames / plays:.2f} s{slower}, {arguments.target.stat().st_size / 1e6:.0f} MB, sheet {sheet.name}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
