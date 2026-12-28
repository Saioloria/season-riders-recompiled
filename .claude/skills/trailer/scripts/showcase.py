# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow>=10", "numpy>=1.26"]
# ///
# From the skill showcase-video of https://github.com/fthomys/skills (d181e44), copyright (c) 2026 Fabian Thomys, MIT, see ../LICENSE.
# Changed for Season Riders Recompiled on 2026-12-28: colours and font of docs/design/style.md, seasons, brush stroke, key pictures, quiet work.
"""Cut a trailer of Season Riders Recompiled from a storyboard.

    uv run showcase.py check  STORYBOARD.json                      files, lengths, texts that do not fit
    uv run showcase.py stills STORYBOARD.json OUT.jpg [SECONDS...] a contact sheet, without seconds one or two of each scene
    uv run showcase.py render STORYBOARD.json OUT.mp4 [--draft] [--jobs 6 --fast]
    uv run showcase.py thumbnail STORYBOARD.json OUT.jpg           the picture for previews, also the first frame of the video
    uv run showcase.py fit VIDEO.mp4 OUT.mp4 --mb 20               the same video, small enough for a place with a limit

The storyboard is described in references/storyboard.md. Paths in it count from its own folder, with "repo:" in front from the repository. Needs ffmpeg and ffprobe.
It works on one scene at a time with the lowest priority, so that the computer stays usable. --jobs and --fast are for when nobody sits at it.
"""

import argparse
import copy
import json
import math
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
from pathlib import Path

import numpy as np
from PIL import Image, ImageColor, ImageDraw, ImageEnhance, ImageFilter, ImageFont

import keycaps

ROOT = Path(__file__).resolve().parents[4]
SEASONS = {"autumn": "#3FBF8A", "winter": "#9A5CF5", "spring": "#FF86BD", "summer": "#FF5A26"}
STYLE = {"text": "#FFFFFF", "second": "#B4BCCB", "accent": "#B4BCCB", "edge": "#05070D", "plate": "#05070D", "settings": "#151A2C",
         "title_font": "repo:assets/launcher/Sansita-ExtraBold.ttf", "text_font": "repo:assets/launcher/Sansita-Bold.ttf"} | SEASONS
STROKE = ROOT / "assets" / "launcher" / "stroke.png"
PROMPTS = ROOT / "assets" / "prompts"
FALLBACK_FONTS = ["/System/Library/Fonts/Supplemental/Arial Bold.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
                  "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf", "C:/Windows/Fonts/arialbd.ttf"]
IMAGES = {".png", ".jpg", ".jpeg", ".webp", ".bmp"}
RATE = 48000


def ease(t):
    t = min(max(t, 0.0), 1.0)
    return t * t * (3 - 2 * t)


def at_time(points, t):
    """A number, or [[second, value], ...] with a smooth way between them."""
    if not isinstance(points, list):
        return points
    if t <= points[0][0]:
        return points[0][1]
    for (a, x), (b, y) in zip(points, points[1:]):
        if t < b:
            return x + (y - x) * ease((t - a) / (b - a))
    return points[-1][1]


def as_list(value):
    return [] if value is None else value if isinstance(value, list) else [value]


class Board:
    def __init__(self, path, scale=1.0):
        path = Path(path).resolve()
        data = json.loads(path.read_text(encoding="utf-8"))
        self.folder, self.data, self.scale = path.parent, data, scale
        self.w, self.h = (round(v * scale / 2) * 2 for v in data.get("size", [1920, 1080]))
        self.fps = data.get("fps", 60)
        self.style = STYLE | ({"accent": SEASONS[data["season"]]} if "season" in data else {}) | data.get("style", {})
        # Sizes below are for a picture 1440 high; upright ones go by their width, or no line would fit.
        self.unit = min(self.h / 1440, self.w / 1100)
        self.scenes, frame = data["scenes"], 0
        for number, scene in enumerate(self.scenes):
            seconds = scene["seconds"] if "seconds" in scene else scene["beats"] * data["beat"]
            scene.setdefault("name", f"scene {number + 1}")
            # Counted from the beginning, so that rounding never adds up and cuts stay on the beat.
            scene["start"] = frame / self.fps
            begin = sum(s["exact"] for s in self.scenes[:number])
            scene["exact"] = seconds
            scene["first"], scene["last"] = round(begin * self.fps), round((begin + seconds) * self.fps)
            frame = scene["last"]
        self.frames = frame

    def for_scene(self, scene):
        """The same board, with the colour of the scene's season as the accent."""
        if "season" not in scene:
            return self
        board = copy.copy(self)
        board.style = self.style | {"accent": SEASONS[scene["season"]]}
        return board

    def file(self, name):
        if name.startswith("repo:"):
            return ROOT / name[5:]
        path = Path(os.path.expanduser(name))
        return path if path.is_absolute() else self.folder / path

    def colour(self, name):
        return ImageColor.getrgb(self.style.get(name, name))[:3]

    def font(self, which, size):
        name = self.style.get(which) or self.style.get("title_font") or self.style.get("text_font")
        path = self.file(name) if name and self.file(name).exists() else next((f for f in FALLBACK_FONTS if Path(f).exists()), None)
        return font_file(str(path), max(8, round(size * self.unit)))


@lru_cache(maxsize=64)
def font_file(path, size):
    return ImageFont.truetype(path, size)


@lru_cache(maxsize=64)
def probe(path):
    found = json.loads(subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-count_packets", "-show_entries",
                                       "stream=width,height,avg_frame_rate,nb_read_packets", "-of", "json", path], capture_output=True, text=True, check=True).stdout)["streams"][0]
    over, under = map(int, found["avg_frame_rate"].split("/"))
    return found["width"], found["height"], over / under, int(found["nb_read_packets"])


class Clip:
    """The pictures of a video, or a still one, at the size they are asked for."""

    def __init__(self, board, spec, native=False):
        self.board, self.spec = board, spec
        self.path = str(board.file(spec["file"]))
        self.still = Path(self.path).suffix.lower() in IMAGES
        self.process, self.at, self.picture = None, None, None
        if self.still:
            self.width, self.height = Image.open(self.path).size
        else:
            self.width, self.height, self.fps, self.count = probe(self.path)
        w, h = board.w, board.h
        fit = spec.get("fit", "contain")
        grow = (max if fit == "cover" else min)(w / self.width, h / self.height)
        self.size = (self.width, self.height) if native else (round(self.width * grow), round(self.height * grow))

    def index(self, t):
        number = math.floor((self.spec.get("from", 0) + t * self.spec.get("speed", 1)) * self.fps + 1e-6)
        hold = self.spec.get("hold", 1)
        return min(max(number // hold * hold, 0), self.count - 1)

    def raw(self, t):
        if self.still:
            if self.picture is None:
                self.picture = Image.open(self.path).convert("RGB").resize(self.size, Image.LANCZOS)
            return self.picture
        wanted, (w, h) = self.index(t), self.size
        if self.process is None or wanted < self.at or wanted > self.at + 60:
            self.close()
            self.process = subprocess.Popen(["ffmpeg", "-v", "error", "-threads", "2", "-ss", f"{max(0, (wanted - .5) / self.fps):.6f}", "-i", self.path, "-an", "-vf",
                                             f"scale={w}:{h}:flags={self.spec.get('scaling', 'bicubic')}", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
            self.at = wanted - 1
        while self.at < wanted:
            data = self.process.stdout.read(w * h * 3)
            if len(data) < w * h * 3:
                break
            self.picture, self.at = Image.frombuffer("RGB", (w, h), data), self.at + 1
        return self.picture

    def frame(self, t):
        """As large as the video, with what is missing in the colour of `back`."""
        board, picture = self.board, self.raw(t)
        for enhance, much in zip((ImageEnhance.Brightness, ImageEnhance.Contrast, ImageEnhance.Color), self.spec.get("grade", ())):
            picture = enhance(picture).enhance(much)
        zoom = at_time(self.spec.get("zoom", 1), t)
        if zoom != 1:
            w, h = picture.width / zoom, picture.height / zoom
            x, y = ((picture.width - w) * self.spec.get("x", .5), (picture.height - h) * self.spec.get("y", .5))
            picture = picture.resize(picture.size, Image.BICUBIC, (x, y, x + w, y + h))
        if picture.size == (board.w, board.h):
            return picture.copy()
        image = Image.new("RGB", (board.w, board.h), board.colour(self.spec.get("back", "#000000")))
        image.paste(picture, ((board.w - picture.width) // 2, (board.h - picture.height) // 2))
        return image

    def shaped(self, t, ratio):
        """Cut from the middle to this shape and as large as fits."""
        board, picture = self.board, self.raw(t)
        ratio = min(ratio, picture.width / picture.height)
        w, h = (round(board.h * ratio), board.h) if ratio <= board.w / board.h else (board.w, round(board.w / ratio))
        across = picture.height * ratio
        left = (picture.width - across) / 2
        image = Image.new("RGB", (board.w, board.h))
        image.paste(picture.resize((w, h), Image.LANCZOS, (left, 0, left + across, picture.height)), ((board.w - w) // 2, (board.h - h) // 2))
        return image

    def close(self):
        if self.process:
            self.process.stdout.close()
            self.process.kill()
            self.process.wait()
            self.process = None


def faded(layer, part):
    if part >= 1:
        return layer
    layer = layer.copy()
    layer.putalpha(layer.getchannel("A").point(lambda a: a * part))
    return layer


def put(image, layer, x, y, part=1.0):
    if part > 0:
        layer = faded(layer, part)
        image.paste(layer, (round(x), round(y)), layer)


def presence(spec, t, length):
    """How much of something is there, with a short fade at both ends. While the next scene comes over it, it goes first."""
    fade = spec.get("fade", .3)
    begin, end = spec.get("at", 0), spec.get("until")
    part = 1.0 if begin <= 0 and spec.get("fade") is None else ease((t - begin) / max(fade, 1e-3)) if t >= begin else 0.0
    if t > length and not spec.get("stays"):
        part *= 1 - ease((t - length) / .2)
    return part if end is None else min(part, ease((end - t) / max(fade, 1e-3)))


def tinted(path, width, height, colour):
    """A black and white shape of ours in one colour."""
    shape = Image.open(path).convert("RGBA").getchannel("A").resize((max(1, round(width)), max(1, round(height))), Image.LANCZOS)
    layer = Image.new("RGBA", shape.size, colour + (0,))
    layer.putalpha(shape)
    return layer


def cut_plate(draw, w, h, corner, fill):
    """The plate of our icons: straight edges, two corners cut off."""
    draw.polygon([(corner, 0), (w - 1, 0), (w - 1, h - 1 - corner), (w - 1 - corner, h - 1), (0, h - 1), (0, corner)], fill)


def prompt_picture(name):
    """A key such as "W", or the name of a file in assets/prompts without its ending."""
    known = {"mouse-left": "mouse_left", "mouse-right": "mouse_right"}
    for stem in (known.get(name, name), "key_" + name.lower().replace(" ", "_")):
        if (PROMPTS / f"{stem}.png").exists():
            return PROMPTS / f"{stem}.png"
    return None


def enlarged(path, size):
    """The pictures have 64 pixels. Their edges are made hard again after enlarging."""
    pixels = np.asarray(Image.open(path).convert("RGBA")).astype("f4") / 255
    pixels[..., :3] *= pixels[..., 3:]
    planes = [np.asarray(Image.fromarray(pixels[..., i]).resize((size, size), Image.BICUBIC)) for i in range(4)]
    alpha = np.maximum(planes[3], 1e-3)
    hard = np.clip((planes[3] - .5) * max(1, size / 64) + .5, 0, 1)
    return Image.fromarray((np.clip(np.dstack([plane / alpha for plane in planes[:3]] + [hard]), 0, 1) * 255).astype("u1"), "RGBA")


class Painter:
    """The still layers of a scene, each drawn once."""

    def __init__(self, board):
        self.board, self.kept = board, {}

    def keep(self, key, make):
        if key not in self.kept:
            self.kept[key] = make()
        return self.kept[key]

    def text(self, lines, align="m", stroke=False):
        """[(text, font, size, colour)] below one another, with a dark edge and a soft shadow, readable on any picture."""
        def make():
            b, u = self.board, self.board.unit
            fonts = [b.font(f, s) for _, f, s, _ in lines]
            edges = [max(2, round(s * .062 * u)) for _, _, s, _ in lines]
            widths = [f.getlength(line[0]) for f, line in zip(fonts, lines)]
            steps = [round(s * 1.22 * u) for _, _, s, _ in lines]
            brush = min(widths[0] * .065, lines[0][2] * .30 * u) if stroke else 0
            steps[0] += round(brush)
            pad = round(60 * u)
            layer = Image.new("RGBA", (round(max(widths)) + 2 * pad, sum(steps) + 2 * pad), b.colour("edge") + (0,))
            draw, y = ImageDraw.Draw(layer), pad
            for i, ((text, _, size, colour), font, edge, wide, step) in enumerate(zip(lines, fonts, edges, widths, steps)):
                x = pad if align == "l" else (layer.width - wide) / 2
                base = y + size * 1.22 * .80 * u
                draw.text((x, base), text, b.colour(colour), font, "ls", stroke_width=edge, stroke_fill=b.colour("edge"))
                if i == 0 and brush:
                    layer.alpha_composite(tinted(STROKE, wide, brush, b.colour("accent")), (round(x), round(base + size * .22 * u)))
                y += step
            shadow = Image.new("RGBA", layer.size, b.colour("edge") + (0,))
            shadow.putalpha(layer.getchannel("A").filter(ImageFilter.GaussianBlur(14 * u)).point(lambda a: a * .75))
            return Image.alpha_composite(shadow, layer), pad
        return self.keep(("text", str(lines), align, stroke), make)

    def tag(self, text, new):
        def make():
            b, u = self.board, self.board.unit
            font = b.font("text_font", 46)
            wide = font.getlength(text)
            w, h = round(wide + 60 * u), round((100 if new else 84) * u)
            layer = Image.new("RGBA", (w, h))
            draw = ImageDraw.Draw(layer)
            cut_plate(draw, w, h, 14 * u, b.colour("plate") + (235,))
            draw.text((w / 2, 44 * u), text, b.colour("text" if new else "second"), font, "mm")
            if new and STROKE.exists():
                layer.alpha_composite(tinted(STROKE, wide, 10 * u, b.colour("accent")), (round((w - wide) / 2), round(74 * u)))
            return layer
        return self.keep(("tag", text, new), make)

    def key(self, name, down):
        """A key of a keyboard. The name of a picture in assets/prompts gives that picture on a plate."""
        def make():
            b, u = self.board, self.board.unit
            path = prompt_picture(name) if "_" in name or "-" in name else None
            if not path:
                return keycaps.key(name, round(215 * u), lambda size: ImageFont.truetype(str(b.file(b.style["title_font"])), round(size)), down, "#%02x%02x%02x" % b.colour("accent"))
            size, sink, inside = round(124 * u), round(8 * u), round(100 * u)
            face, layer = Image.new("RGBA", (size, size)), Image.new("RGBA", (size, size + sink))
            cut_plate(ImageDraw.Draw(face), size, size, 14 * u, b.colour("accent" if down else "plate") + (235,))
            face.alpha_composite(enlarged(path, inside), ((size - inside) // 2, (size - inside) // 2))
            layer.paste(face, (0, round(sink * down)))
            return layer
        return self.keep(("key", name, down), make)

    def gamepad(self, stick, pressed):
        return self.keep(("gamepad", stick, pressed), lambda: keycaps.gamepad(round(270 * self.board.unit), stick, pressed, "#%02x%02x%02x" % self.board.colour("accent")))

    def icon(self, name, size):
        """One of the silver icons of tools/icons.py."""
        def make():
            sys.path.insert(0, str(ROOT / "tools"))
            import icons
            high = round(size * self.board.unit)
            return Image.frombytes("RGBA", (high, high), b"".join(bytes(row) for row in icons.paint(icons.ICONS[name](), high)))
        return self.keep(("icon", name, size), make)

    def logo(self, spec):
        def make():
            b = self.board
            image = Image.open(b.file(spec["file"])).convert("RGBA")
            high = round(spec.get("height", .7) * b.h * 1.04)
            image = image.resize((round(image.width * high / image.height), high), Image.LANCZOS)
            edge = round(90 * b.unit)
            whole = Image.new("RGBA", (image.width + 2 * edge, image.height + 2 * edge))
            whole.paste(image, (edge, edge))
            if spec.get("glow"):
                glow = Image.new("RGBA", whole.size, b.colour(spec["glow"]) + (0,))
                glow.putalpha(whole.getchannel("A").filter(ImageFilter.GaussianBlur(34 * b.unit)).point(lambda a: a * .6))
                whole = Image.alpha_composite(glow, whole)
            return whole
        return self.keep(("logo", spec["file"], spec.get("height")), make)


class Scene:
    def __init__(self, board, scene):
        self.board, self.scene, self.length = board, scene, scene["exact"]
        self.board = board = board.for_scene(scene)
        self.paint = Painter(board)
        shape = "shape" in scene
        self.video = Clip(board, scene["video"], shape) if "video" in scene else None
        self.before = Clip(board, scene["before"]) if "before" in scene else None

    def captions(self, image, t, side):
        b, u = self.board, self.board.unit
        for spec in as_list(self.scene.get("captions")):
            part = presence(spec, t, self.length)
            if spec.get("side", "all") != side or part <= 0:
                continue
            place = spec.get("place", "bottom")
            align = "l" if place.endswith("left") else "m"
            big = spec.get("size", 150 if place in ("bottom", "middle", "top") else 96)
            lines = [(spec["title"], "title_font", big, spec.get("colour", "text"))] if spec.get("title") else []
            lines += [(line, "text_font", spec.get("line_size", 60), "text") for line in as_list(spec.get("line"))]
            layer, pad = self.paint.text(lines, align, spec.get("stroke", True) and bool(spec.get("title")) and STROKE.exists())
            x = 90 * u - pad if align == "l" else (b.w - layer.width) / 2
            y = {"top": 60 * u - pad, "midd": (b.h - layer.height) / 2}.get(place[:4], b.h - 44 * u - layer.height + pad)
            if place.startswith("top"):
                y = 60 * u - pad
            if "y" in spec:
                y = b.h * spec["y"] - layer.height / 2
            put(image, layer, x, y, part)

    def layer(self, clip, t, side):
        """One of the two sides of a comparison, with what belongs to it."""
        image = clip.frame(t)
        tags = self.scene.get("tags")
        if tags:
            left = (side == "before") != (self.scene.get("reveal", "right") == "left")
            layer = self.paint.tag(tags[0 if side == "before" else 1], side == "after")
            put(image, layer, self.board.w * (.25 if left else .75) - layer.width / 2, self.tag_y())
        self.captions(image, t, side)
        return image

    def tag_y(self):
        return self.scene["tags_y"] * self.board.h if "tags_y" in self.scene else 54 * self.board.unit

    def compared(self, t):
        b, scene = self.board, self.scene
        x = round(at_time(scene.get("line", .5), t) * b.w)
        left_is_new = scene.get("reveal", "right") == "left"
        first, second = ("video", "before") if left_is_new else ("before", "video")
        sides = {"video": (self.video, "after"), "before": (self.before, "before")}
        if x >= b.w:
            return self.layer(*self.turned(sides[first], t))
        image = self.layer(*self.turned(sides[second], t))
        if x > 0:
            image.paste(self.layer(*self.turned(sides[first], t)).crop((0, 0, x, b.h)), (0, 0))
        u, colour = b.unit, np.array(b.colour("accent"), "f4")
        near, far = max(0, x - round(100 * u)), min(b.w, x + round(100 * u))
        if near < far:
            strip = np.asarray(image.crop((near, 0, far, b.h))).astype("f4")
            glow = np.exp(-(((np.arange(near, far) - x) / (26 * u)) ** 2))[None, :, None] * .55
            strip += (colour - strip) * glow
            middle = np.abs(np.arange(near, far) - x) <= 4 * u
            strip[:, middle] = 255
            image.paste(Image.fromarray(strip.astype("u1")), (near, 0))
        return image

    @staticmethod
    def turned(side, t):
        return side[0], t, side[1]

    def keys(self, image, t):
        """Each key with what it does beside it, as at the bottom of the launcher. A gamepad has a word on both sides."""
        spec = self.scene.get("keys")
        if not spec:
            return
        b, u, words = self.board, self.board.unit, spec.get("labels", {})

        def down(name):
            much = max([min(t - a, z - t) / .08 for n, a, z in spec["pressed"] if n == name and a <= t < z] or [0])
            return min(4, math.ceil(4 * much)) / 4

        def word(name):
            line = [(words[name], "title_font", 78, "text")]
            return [(self.paint.text(line), 1), (self.paint.text(line, stroke=STROKE.exists()), down(name))]

        row = []
        for name in spec["show"]:
            if name == "gamepad":
                pressed = tuple(n for n in keycaps.BUTTONS if down(n) > .5)
                row += [word("stick")] if "stick" in words else []
                row += [self.paint.gamepad(down("stick"), pressed)]
                row += [word(n) for n in keycaps.BUTTONS if n in words]
            else:
                row += [self.paint.key(name, down(name))] + ([word(name)] if name in words else [])
        sizes = [part.width if isinstance(part, Image.Image) else part[0][0][0].width - 2 * part[0][0][1] for part in row]
        gaps = [0] + [(52 if isinstance(part, Image.Image) and "gamepad" not in spec["show"] else 6) * u for part in row[1:]]
        wide, middle = sum(sizes) + sum(gaps), b.h * spec.get("y", .86)
        x = {"left": 90 * u, "right": b.w - 90 * u - wide}.get(spec.get("place", "middle"), (b.w - wide) / 2)
        shown = presence(spec, t, self.length)
        for part, size, gap in zip(row, sizes, gaps):
            x += gap
            if isinstance(part, Image.Image):
                put(image, part, x, middle - part.height / 2, shown)
            else:
                (plain, pad), _ = part[0]
                for (layer, _), much in part:
                    put(image, layer, x - pad, middle - plain.height / 2, shown * much)
            x += size

    def frame(self, t):
        b, scene = self.board, self.scene
        if self.before:
            image = self.compared(t)
        elif self.video:
            image = self.video.shaped(t, at_time(scene["shape"], t)) if "shape" in scene else self.video.frame(t)
            if scene.get("tags"):
                layer = self.paint.tag(as_list(scene["tags"])[0], True)
                put(image, layer, (b.w - layer.width) / 2, self.tag_y())
        else:
            image = Image.new("RGB", (b.w, b.h), b.colour(scene.get("colour", "edge")))
        blur, dim = at_time(scene.get("blur", 0), t), at_time(scene.get("dim", 0), t)
        if blur > 0:
            small = image.resize((b.w // 4, b.h // 4), Image.BOX).filter(ImageFilter.GaussianBlur(5 * b.unit * blur + .01)).resize((b.w, b.h), Image.BICUBIC)
            image = Image.blend(image, small, min(1, 2 * blur))
        if dim > 0:
            image = Image.blend(image, Image.new("RGB", (b.w, b.h), b.colour(scene.get("dim_colour", "edge"))), dim)
        for spec in as_list(scene.get("logo")):
            since = t - spec.get("at", 0)
            if since > 0:
                whole = self.paint.logo(spec)
                size = (.80 + .20 * (1 - (1 - min(since / .45, 1)) ** 3)) * (1 + .010 * min(since, 4)) / 1.04
                mark = whole.resize((round(whole.width * size), round(whole.height * size)), Image.LANCZOS)
                put(image, mark, b.w * spec.get("x", .5) - mark.width / 2, b.h * spec.get("y", .5) - mark.height / 2, ease(since / .22))
        for spec in as_list(scene.get("texts")):
            layer, pad = self.paint.text([(line, spec.get("font", "text_font"), spec.get("size", 60), spec.get("colour", "text")) for line in as_list(spec["text"])])
            left, part = b.w * spec.get("x", .5) - layer.width / 2, presence(spec, t, self.length)
            if "icon" in spec:
                left = b.w * spec.get("x", .5) - pad
                icon = self.paint.icon(spec["icon"], spec.get("size", 60) * 1.25)
                put(image, icon, left + pad - icon.width - 22 * b.unit, b.h * spec["y"] - icon.height / 2, part)
            put(image, layer, left, b.h * spec["y"] - layer.height / 2, part)
        self.keys(image, t)
        self.captions(image, t, "all")
        light = min(ease(t / scene["fade_in"]) if scene.get("fade_in") else 1, ease((self.length - t) / scene["fade_out"]) if scene.get("fade_out") else 1)
        if light < 1:
            image = Image.blend(Image.new("RGB", image.size), image, light)
        return image

    def close(self):
        for clip in (self.video, self.before):
            if clip:
                clip.close()


def blend_after(board, number):
    """How long the next scene still shows this one."""
    return board.scenes[number + 1].get("blend", 0) if number + 1 < len(board.scenes) else 0


class Joined:
    """A scene, and while it comes the one before it, which goes on underneath."""
    def __init__(self, board, number):
        self.board, self.number = board, number
        self.scene, self.last = Scene(board, board.scenes[number]), None
        self.blend = board.scenes[number].get("blend", 0) if number else 0

    def frame(self, t):
        image = self.scene.frame(t)
        if t >= self.blend:
            return image
        if self.last is None:
            old, new = self.board.scenes[self.number - 1], self.board.scenes[self.number]
            for kind, word in (("captions", "title"), ("texts", "text")):
                kept = [spec.get(word) for spec in as_list(new.get(kind))]
                for spec in as_list(old.get(kind)):
                    spec["stays"] = spec.get(word) in kept
            self.last = Scene(self.board, old)
        return Image.blend(self.last.frame(self.last.length + t), image, ease((t + 1 / self.board.fps) / self.blend))

    def close(self):
        for scene in (self.scene, self.last):
            if scene:
                scene.close()


def encode(size, fps, target, draft):
    quality = ["-preset", "veryfast", "-crf", "22"] if draft else ["-preset", "fast", "-crf", "15"]
    return ["ffmpeg", "-y", "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{size[0]}x{size[1]}", "-r", str(fps), "-i", "-", "-vf",
            "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p", "-c:v", "libx264", *quality, "-threads", "2", "-colorspace", "bt709",
            "-color_primaries", "bt709", "-color_trc", "bt709", "-video_track_timescale", "60000", str(target)]


def thumbnail(board):
    """A scene of its own, as it is once everything in it has come."""
    spec = {"exact": 10.0, "name": "thumbnail", **board.data["thumbnail"]}
    scene = Scene(board, spec)
    image = scene.frame(5.0)
    scene.close()
    return image


def part(job):
    path, scale, number, first, last, target, draft = job
    board = Board(path, scale)
    data = board.scenes[number]
    scene = Joined(board, number)
    encoder = subprocess.Popen(encode((board.w, board.h), board.fps, target, draft), stdin=subprocess.PIPE)
    for frame in range(first, last):
        # Messengers and folders show the first frame as the preview; for a sixtieth of a second nobody sees it in the video.
        cover = frame == 0 and "thumbnail" in board.data
        encoder.stdin.write((thumbnail(board) if cover else scene.frame((frame - data["first"]) / board.fps)).tobytes())
    encoder.stdin.close()
    scene.close()
    if encoder.wait():
        raise RuntimeError(f"ffmpeg failed on {data['name']}")
    return last - first


def samples(path, start, length):
    done = subprocess.run(["ffmpeg", "-v", "error", "-ss", f"{max(0, start):.6f}", "-t", f"{length:.6f}", "-i", str(path), "-vn", "-ac", "2", "-ar", str(RATE), "-f", "f32le", "-"],
                          capture_output=True, check=True)
    return np.frombuffer(done.stdout, "<f4").reshape(-1, 2).copy()


def muffled(x):
    """As from a small old television: one channel, without the lowest and the highest."""
    spectrum = np.fft.rfft(x.mean(1))
    f = np.fft.rfftfreq(len(x), 1 / RATE)
    spectrum *= 1 / np.sqrt(1 + (220 / np.maximum(f, 1)) ** 4) / np.sqrt(1 + (f / 3000) ** 6)
    return np.repeat(np.fft.irfft(spectrum, len(x))[:, None], 2, 1).astype("f4")


def add(mix, x, at, gain, fade_in=.01, fade_out=.03):
    first = round(at * RATE)
    x = x[:max(0, len(mix) - first)] * 10 ** (gain / 20)
    for fade, back in ((fade_in, False), (fade_out, True)):
        n = min(len(x), round(fade * RATE))
        if n:
            ramp = np.linspace(0, 1, n, dtype="f4")[:, None]
            if back:
                x[-n:] *= ramp[::-1]
            else:
                x[:n] *= ramp
    mix[first:first + len(x)] += x


def sound(board, target):
    length = board.frames / board.fps
    mix = np.zeros((round(length * RATE), 2), "f4")
    for spec in as_list(board.data.get("music")):
        begin = spec.get("at", 0)
        x = samples(board.file(spec["file"]), spec.get("from", 0), min(spec.get("until", length), length) - begin)
        clear = spec.get("muffle_until")
        if clear:
            small, n, k = muffled(x), round(clear * RATE), round(.5 * RATE)
            turn = np.clip((np.arange(len(x)) - n) / k, 0, 1).astype("f4")[:, None]
            x = small * (1 - turn) * .9 + x * turn
        add(mix, x, begin, spec.get("gain", 0), spec.get("fade_in", .05), spec.get("fade_out", 1.5))
    for number, scene in enumerate(board.scenes):
        begin, more = scene["first"] / board.fps, blend_after(board, number)
        for spec in as_list(scene.get("sound")):
            at = spec.get("at", 0)
            x = samples(board.file(spec["file"]), spec.get("from", 0), min(spec.get("until", scene["exact"] + more), length - begin) - at)
            add(mix, muffled(x) if spec.get("muffled") else x, begin + at, spec.get("gain", 0), max(.03, 0 if at else scene.get("blend", 0)), max(.12, more))
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-f", "f32le", "-ar", str(RATE), "-ac", "2", "-i", "-", str(target)], input=mix.tobytes(), check=True)


def loudness(path, wanted):
    """Two passes, so that the whole piece is moved and not pumped."""
    first = subprocess.run(["ffmpeg", "-hide_banner", "-i", path, "-af", f"loudnorm=I={wanted}:TP=-1.5:LRA=11:print_format=json", "-f", "null", "-"], capture_output=True, text=True).stderr
    m = json.loads(first[first.rindex("{"):first.rindex("}") + 1])
    if m["input_i"] == "-inf":
        return "anull"
    return (f"loudnorm=I={wanted}:TP=-1.5:LRA=11:measured_I={m['input_i']}:measured_TP={m['input_tp']}:measured_LRA={m['input_lra']}:"
            f"measured_thresh={m['input_thresh']}:offset={m['target_offset']}:linear=true")


def render(path, target, jobs, draft, anyway=False):
    if check(path) and not anyway:
        sys.exit("not rendered: put right what is named above, or use --anyway")
    scale = .5 if draft else 1.0
    board = Board(path, scale)
    with tempfile.TemporaryDirectory(prefix="showcase-") as folder:
        folder, parts = Path(folder), []
        for number, scene in enumerate(board.scenes):
            count = max(1, round((scene["last"] - scene["first"]) / 100))
            edges = [scene["first"] + (scene["last"] - scene["first"]) * i // count for i in range(count + 1)]
            parts += [(path, scale, number, a, b, folder / f"{len(parts) + i:04}.mp4", draft) for i, (a, b) in enumerate(zip(edges, edges[1:]))]
        # The sound first: it takes seconds, and what is wrong with it shows before the long part.
        sound(board, folder / "sound.wav")
        with ProcessPoolExecutor(jobs) as pool:
            done = 0
            for count in pool.map(part, parts):
                done += count
                print(f"\r{done} of {board.frames} pictures", end="", flush=True)
        print()
        (folder / "list.txt").write_text("".join(f"file '{p[5].as_posix()}'\n" for p in parts), encoding="utf-8")
        subprocess.run(["ffmpeg", "-y", "-v", "error", "-f", "concat", "-safe", "0", "-i", folder / "list.txt", "-i", folder / "sound.wav", "-map", "0:v", "-map", "1:a", "-c:v", "copy",
                        "-af", loudness(folder / "sound.wav", board.data.get("loudness", -14)) + f",aresample={RATE}", "-c:a", "aac", "-b:a", "256k", "-t", f"{board.frames / board.fps:.4f}",
                        "-movflags", "+faststart", target], check=True)
    width, height, fps, frames = probe(str(target))
    print(f"{target}: {width}x{height}, {fps:g} frames a second, {frames} frames, {frames / fps:.2f} s, {Path(target).stat().st_size / 1e6:.0f} MB")
    if frames != board.frames:
        sys.exit(f"{board.frames} frames were wanted")


def still(job):
    path, seconds = job
    board = Board(path)
    frame = min(round(seconds * board.fps), board.frames - 1)
    number = next(i for i, s in enumerate(board.scenes) if s["first"] <= frame < s["last"])
    scene = Joined(board, number)
    image = scene.frame((frame - board.scenes[number]["first"]) / board.fps)
    scene.close()
    image = image.resize((960, round(960 * board.h / board.w)), Image.LANCZOS)
    label = f"{seconds:.2f} s  {board.scenes[number]['name']}"
    ImageDraw.Draw(image).text((8, 6), label, (255, 255, 0), stroke_width=2, stroke_fill=(0, 0, 0))
    return image


def stills(path, target, seconds, jobs):
    board = Board(path)
    if not seconds:
        for scene in board.scenes:
            begin, length = scene["first"] / board.fps, scene["exact"]
            seconds += [begin + length * .5] if length < 2 else [begin + length * .3, begin + length * .8]
    with ProcessPoolExecutor(jobs) as pool:
        images = list(pool.map(still, [(path, s) for s in seconds]))
    columns = 2 if len(images) <= 8 else 3
    w, h = images[0].size
    sheet = Image.new("RGB", (w * columns, h * math.ceil(len(images) / columns)))
    for i, image in enumerate(images):
        sheet.paste(image, (i % columns * w, i // columns * h))
    sheet.save(target, quality=88)
    print(target, sheet.size)


def fit(source, target, megabytes):
    """In two passes, as large as the room allows: fewer pixels look better than many that are smeared."""
    width, height, fps, frames = probe(source)
    seconds = frames / fps
    sound_rate = 96 if megabytes / seconds < .4 else 160
    # A little less than the limit, as the container needs some and some sites count in 1000.
    rate = megabytes * 8000 * .95 / seconds - sound_rate
    if rate < 250:
        sys.exit(f"{seconds:.0f} s do not fit into {megabytes:g} MB in a quality worth sending")
    needed = {1440: 9000, 1080: 4500, 720: 1700, 540: 900, 0: 0}
    short = next(h for h, least in needed.items() if rate >= least * fps / 60) or 480
    scale = min(1, short / min(width, height))
    size = [round(v * scale / 2) * 2 for v in (width, height)]
    common = ["-vf", f"scale={size[0]}:{size[1]}:flags=lanczos", "-c:v", "libx264", "-preset", "slow", "-b:v", f"{rate:.0f}k", "-maxrate", f"{rate * 2:.0f}k", "-bufsize", f"{rate * 4:.0f}k",
              "-pix_fmt", "yuv420p", "-threads", str(max(1, (os.cpu_count() or 4) // 2))]
    with tempfile.TemporaryDirectory(prefix="showcase-") as folder:
        log = ["-passlogfile", f"{folder}/pass"]
        subprocess.run(["ffmpeg", "-y", "-v", "error", "-i", source, *common, *log, "-pass", "1", "-an", "-f", "null", "-"], check=True)
        subprocess.run(["ffmpeg", "-y", "-v", "error", "-i", source, *common, *log, "-pass", "2", "-c:a", "aac", "-b:a", f"{sound_rate}k", "-movflags", "+faststart", target], check=True)
    print(f"{target}: {size[0]}x{size[1]}, {fps:.0f} frames a second, {seconds:.1f} s, {Path(target).stat().st_size / 1e6:.1f} MB of {megabytes:g}")


def last_seen(scene, which):
    """A side of a comparison that the line has covered for good needs no more pictures."""
    if "before" not in scene:
        return scene["exact"]
    left = (which == "video") == (scene.get("reveal", "right") == "left")
    seen = [t for t in np.arange(0, scene["exact"], .05) if (at_time(scene.get("line", .5), t) > 0 if left else at_time(scene.get("line", .5), t) < 1)]
    return min(scene["exact"], float(seen[-1]) + .05) if seen else 0


def quietly():
    """Whoever sits at the computer should not notice the work."""
    if os.name == "nt":
        import ctypes
        kernel = ctypes.windll.kernel32
        kernel.GetCurrentProcess.restype = ctypes.c_void_p
        kernel.SetPriorityClass(ctypes.c_void_p(kernel.GetCurrentProcess()), 0x40)
    else:
        os.nice(19)


def check(path):
    board, faults = Board(path), []
    for name in ("title_font", "text_font"):
        if not board.file(board.style[name]).exists():
            faults.append(f"font {board.style[name]} is missing")
    for number, scene in enumerate(board.scenes):
        name, more = scene["name"], blend_after(board, number)
        for which in ("video", "before"):
            spec = scene.get(which)
            if not spec:
                continue
            if not board.file(spec["file"]).exists():
                faults.append(f"{name}: {spec['file']} is missing")
                continue
            clip = Clip(board, spec)
            if not clip.still:
                seen = last_seen(scene, which)
                needed = spec.get("from", 0) + (seen + (more if seen == scene["exact"] else 0)) * spec.get("speed", 1)
                if needed > clip.count / clip.fps + .02:
                    faults.append(f"{name}: {spec['file']} is {clip.count / clip.fps:.2f} s long, {needed:.2f} s are needed")
        if scene.get("season", "autumn") not in SEASONS:
            faults.append(f"{name}: {scene['season']} is no season")
        for spec in as_list(scene.get("sound")) + as_list(scene.get("logo")):
            if not board.file(spec["file"]).exists():
                faults.append(f"{name}: {spec['file']} is missing")
        for spec in as_list(scene.get("captions")):
            lines = ([(spec["title"], "title_font", spec.get("size", 150))] if spec.get("title") else []) + [(x, "text_font", spec.get("line_size", 60)) for x in as_list(spec.get("line"))]
            for text, font, size in lines:
                if board.font(font, size).getlength(text) > board.w * .92:
                    faults.append(f"{name}: \"{text}\" is wider than the picture")
                begin, end = spec.get("at", 0), spec.get("until", scene["exact"])
                if end - begin < .25 * len(text.split()) + .6:
                    faults.append(f"{name}: \"{text}\" is there for {end - begin:.1f} s, too short to read")
        for spec in as_list(scene.get("texts")):
            for text in as_list(spec["text"]):
                if board.font(spec.get("font", "text_font"), spec.get("size", 60)).getlength(text) > board.w * .94:
                    faults.append(f"{name}: \"{text}\" is wider than the picture")
    for spec in as_list(board.data.get("music")):
        if not board.file(spec["file"]).exists():
            faults.append(f"music {spec['file']} is missing")
    for scene in board.scenes:
        print(f"{scene['first'] / board.fps:7.2f} s  {scene['exact']:5.2f} s  {scene['name']}")
    print(f"{board.frames / board.fps:7.2f} s in all")
    print("\n".join(faults) or "nothing is missing")
    return 1 if faults else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("what", choices=["check", "stills", "render", "thumbnail", "fit"])
    parser.add_argument("board")
    parser.add_argument("target", nargs="?")
    parser.add_argument("seconds", nargs="*", type=float)
    parser.add_argument("--jobs", type=int, default=1, help="scenes drawn at once, each takes one to two cores")
    parser.add_argument("--fast", action="store_true", help="with the usual priority, when nobody sits at the computer")
    parser.add_argument("--draft", action="store_true", help="half as large and quick, to judge the rhythm")
    parser.add_argument("--mb", type=float, default=20, help="for fit: how large the file may be")
    parser.add_argument("--anyway", action="store_true", help="render although the check has found something")
    args = parser.parse_args()
    if not args.fast:
        quietly()
    if args.what == "check":
        return check(args.board)
    if not args.target:
        parser.error("where to?")
    if args.what == "thumbnail":
        return thumbnail(Board(args.board)).save(args.target, quality=92)
    if args.what == "fit":
        return fit(args.board, args.target, args.mb)
    if args.what == "stills":
        return stills(args.board, args.target, args.seconds, args.jobs)
    return render(args.board, args.target, args.jobs, args.draft, args.anyway)


if __name__ == "__main__":
    sys.exit(main())
