# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow>=10", "numpy>=1.26"]
# ///
# From the skill showcase-video of https://github.com/fthomys/skills (d181e44), copyright (c) 2026 Fabian Thomys, MIT, see ../LICENSE. Unchanged below this line.
"""Take a video or a piece of music apart.

    uv run analyse.py video EXAMPLE.mp4 OUT_FOLDER     its data, cuts, rhythm and contact sheets with the time on each picture
    uv run analyse.py beat MUSIC.wav [FROM] [LENGTH]   tempo, first beat, and the length of a beat in frames
    uv run analyse.py level SOUND.wav                  loudness each second, to find silence and jumps

Needs ffmpeg and ffprobe.
"""

import json
import math
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

SR, HOP, N = 24000, 120, 1024


def load(path, start=0.0, length=None):
    command = ["ffmpeg", "-v", "error", "-ss", str(start), *(["-t", str(length)] if length else []), "-i", str(path), "-vn", "-ac", "1", "-ar", str(SR), "-f", "f32le", "-"]
    return np.frombuffer(subprocess.run(command, capture_output=True, check=True).stdout, "<f4")


def onsets(x):
    frames = np.lib.stride_tricks.sliding_window_view(np.pad(x, (N // 2, N)), N)[::HOP] * np.hanning(N)
    power = np.log1p(100 * np.abs(np.fft.rfft(frames)))
    rise = np.maximum(np.diff(power, axis=0), 0).mean(1)
    return np.convolve(rise - rise.mean(), np.hanning(7) / np.hanning(7).sum(), "same")


def comb(flux, period, steps):
    grid = np.arange(int((len(flux) - 2 - period) / period)) * period
    phases = np.arange(steps) / steps * period
    return phases, np.array([np.interp(grid + p, np.arange(len(flux)), flux).mean() for p in phases])


def tempo(path, start=0.0, length=None):
    x = load(path, start, length)
    if len(x) < 4 * SR or np.abs(x).max() < 1e-4:
        return []
    flux, rate = onsets(x), SR / HOP
    tried = []
    for bpm in np.arange(70, 180, .1):
        phases, score = comb(flux, 60 * rate / bpm, 24)
        tried.append((score.max() / flux.std(), bpm, phases[score.argmax()] / rate + start))
    tried.sort(reverse=True)
    best = []
    for found in tried:
        if all(abs(found[1] - other[1]) > 2 for other in best):
            best.append(found)
        if len(best) == 3:
            return best
    return best


def beat(path, start=0.0, length=None):
    for sure, bpm, first in tempo(path, start, length):
        print(f"{bpm:6.1f} beats a minute, a beat is {60 / bpm:.4f} s or {3600 / bpm:.2f} frames at 60, one of them at {first:.3f} s, clearness {sure:.2f}")
    print("Two tempos in the ratio 2:1 or 3:2 are the same music counted differently: a cut that fits both is safest. Below 1.5 there is no clear beat.")


def level(path):
    x = load(path)
    values = [20 * math.log10(float(np.sqrt((x[i:i + SR] ** 2).mean())) + 1e-6) for i in range(0, len(x), SR)]
    print("dB each second:", " ".join(f"{i}:{v:.0f}" for i, v in enumerate(values)))


def small_frames(path):
    data = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-an", "-vf", "scale=64:36", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], capture_output=True, check=True).stdout
    return np.frombuffer(data, "u1").reshape(-1, 36 * 64 * 3).astype("i2")


def cuts(frames, fps):
    change = np.abs(np.diff(frames, axis=0)).mean(1)
    found = []
    for i, value in enumerate(change):
        near = np.concatenate([change[max(0, i - 6):i], change[i + 1:i + 7]])
        if value > 12 and value > 2.5 * near.mean() and (not found or (i + 1) / fps - found[-1] > .15):
            found.append((i + 1) / fps)
    return found, float((change < .02).mean())


def sheets(path, folder, seconds, wide=480, columns=4, rows=5):
    names = []
    for page in range(0, len(seconds), columns * rows):
        images = []
        for t in seconds[page:page + columns * rows]:
            data = subprocess.run(["ffmpeg", "-v", "error", "-ss", f"{t:.3f}", "-i", str(path), "-frames:v", "1", "-vf", f"scale={wide}:-2", "-f", "image2pipe", "-c:v", "png", "-"], capture_output=True).stdout
            if data:
                import io
                image = Image.open(io.BytesIO(data)).convert("RGB")
                ImageDraw.Draw(image).text((6, 4), f"{t:.2f} s", (255, 255, 0), stroke_width=2, stroke_fill=(0, 0, 0))
                images.append(image)
        if not images:
            continue
        w, h = images[0].size
        sheet = Image.new("RGB", (w * columns, h * math.ceil(len(images) / columns)))
        for i, image in enumerate(images):
            sheet.paste(image, (i % columns * w, i // columns * h))
        names.append(folder / f"sheet-{len(names) + 1}.jpg")
        sheet.save(names[-1], quality=85)
    return names


def video(path, folder):
    folder.mkdir(parents=True, exist_ok=True)
    data = json.loads(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration:stream=codec_type,codec_name,width,height,avg_frame_rate", "-of", "json", str(path)],
                                     capture_output=True, text=True, check=True).stdout)
    length, sound, fps = float(data["format"]["duration"]), False, 0
    for stream in data["streams"]:
        if stream["codec_type"] == "video" and not fps:
            over, under = map(int, stream["avg_frame_rate"].split("/"))
            fps = over / under
            print(f"{stream['width']}x{stream['height']}, {fps:g} frames a second, {length:.1f} s, {stream['codec_name']}")
        sound |= stream["codec_type"] == "audio"
    found, same = cuts(small_frames(path), fps)
    print(f"{len(found)} hard cuts, one every {length / (len(found) + 1):.1f} s: " + " ".join(f"{t:.2f}" for t in found))
    print("soft fades and wipes are not in this list, look for them on the sheets")
    if same > .2:
        print(f"{same:.0%} of the frames are like the one before: what is shown runs at a lower rate")
    if sound:
        best = tempo(path)
        if not best:
            print("silent, or too short for a beat")
        for sure, bpm, first in best:
            period = 60 / bpm
            off = [abs((t - first + period / 2) % period - period / 2) for t in found]
            print(f"{bpm:.1f} beats a minute (clearness {sure:.2f}); cuts are {1000 * float(np.mean(off)) if off else 0:.0f} ms off the beat on average, chance would be {250 * period:.0f}")
        level(path)
    step = max(1.0, length / 100)
    for name in sheets(path, folder, [i * step + .1 for i in range(int(length / step))]):
        print(name)


if __name__ == "__main__":
    if len(sys.argv) < 3 or sys.argv[1] not in ("video", "beat", "level"):
        sys.exit(__doc__)
    if sys.argv[1] == "video":
        video(Path(sys.argv[2]), Path(sys.argv[3] if len(sys.argv) > 3 else "analysis"))
    elif sys.argv[1] == "beat":
        beat(sys.argv[2], *map(float, sys.argv[3:5]))
    else:
        level(sys.argv[2])
