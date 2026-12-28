"""Keys and a gamepad for videos, in the shapes and the silver of docs/design/style.md: cut edges, tilted, with the dark edge of our pointer."""

import math

import numpy as np
from PIL import Image, ImageColor, ImageDraw, ImageFilter

GRID, FINE = 64, 4
TURN = math.radians(-7)
SILVER = ((0.0, "#ffffff"), (0.36, "#b3bccb"), (0.495, "#6f7990"), (0.53, "#7b859b"), (0.70, "#b4bccb"), (1.0, "#f6f8fb"))
SHINE, EDGE, HALO, ROOM = 1.4, 2.6, 4.6, 7
PAD = [(13, 14), (24, 11), (28, 16), (36, 16), (40, 11), (51, 14), (57.5, 24), (63, 46), (59, 55), (51, 55), (42, 43.5), (22, 43.5), (13, 55), (5, 55), (1, 46), (6.5, 24)]
STICK, BUTTONS = (18.7, 27.5), {"north": (45.5, 20.6), "east": (52.2, 27.5), "south": (45.5, 34.4), "west": (38.8, 27.5)}


def ring(count, radius, x, y, turn=.5):
    return [(x + math.cos((i + turn) / count * math.tau) * radius, y + math.sin((i + turn) / count * math.tau) * radius) for i in range(count)]


class Sheet:
    """Shapes on a grid that is 64 units high, drawn larger and tilted."""

    def __init__(self, wide, high):
        self.wide, self.scale = wide, high / (GRID + 2 * ROOM)
        self.size = (round((wide + 2 * ROOM) * self.scale), high)
        self.fine = (self.size[0] * FINE, self.size[1] * FINE)
        self.metal, self.whole = Image.new("L", self.fine), Image.new("L", self.fine)

    def at(self, points):
        for x, y in points:
            x, y = x - self.wide / 2, y - GRID / 2
            yield ((self.wide / 2 + ROOM + x * math.cos(TURN) - y * math.sin(TURN)) * self.scale * FINE, (GRID / 2 + ROOM + x * math.sin(TURN) + y * math.cos(TURN)) * self.scale * FINE)

    def draw(self, points):
        for layer in (self.metal, self.whole):
            ImageDraw.Draw(layer).polygon(list(self.at(points)), 255)

    def cut(self, points):
        ImageDraw.Draw(self.metal).polygon(list(self.at(points)), 0)

    def letters(self, text, font, x, y):
        flat = Image.new("L", self.fine)
        ImageDraw.Draw(flat).text((self.fine[0] / 2, self.fine[1] / 2), text, 255, font, "mm")
        (to_x, to_y), = self.at([(x, y)])
        return flat.rotate(-math.degrees(TURN), Image.BICUBIC, translate=(0, 0)).transform(self.fine, Image.AFFINE, (1, 0, self.fine[0] / 2 - to_x, 0, 1, self.fine[1] / 2 - to_y), Image.BILINEAR)

    def grown(self, much):
        small = self.whole.resize(self.size, Image.BOX)
        reach = max(1, round(much * self.scale))
        for _ in range(reach):
            small = small.filter(ImageFilter.MaxFilter(3))
        return small

    def picture(self, light=None, accent="#ffffff"):
        """The metal on its dark edge. `light` is a mask that shines in the colour of the season."""
        w, h = self.size
        metal = np.asarray(self.metal.resize(self.size, Image.BOX)).astype("f4") / 255
        y = np.clip((np.arange(h) / self.scale - ROOM) / GRID, 0, 1)
        stops = np.array([ImageColor.getrgb(c) for _, c in SILVER], "f4")
        colour = np.stack([np.interp(y, [s for s, _ in SILVER], stops[:, i]) for i in range(3)], 1)[:, None, :].repeat(w, 1)
        step = max(1, round(SHINE * self.scale))
        shine = np.clip(metal - np.vstack([np.zeros((step, w), "f4"), metal[:-step]]), 0, 1)[..., None]
        colour = colour + (255 - colour) * shine
        out = Image.new("RGBA", self.size)
        for much, alpha in ((HALO, 90), (EDGE, 255)):
            layer = Image.new("RGBA", self.size, (5, 7, 13, 0))
            layer.putalpha(self.grown(much).point(lambda a, alpha=alpha: a * alpha // 255))
            out.alpha_composite(layer)
        if light is not None:
            layer = Image.new("RGBA", self.size, ImageColor.getrgb(accent) + (0,))
            layer.putalpha(light.resize(self.size, Image.BOX))
            out.alpha_composite(layer)
        out.alpha_composite(Image.fromarray(np.dstack([colour, metal * 255]).astype("u1"), "RGBA"))
        return out


def key(text, high, font_at, down, accent):
    """A key of a keyboard: a cap on its base. `down` goes from 0 to 1: the cap sinks and light comes out around it."""
    size = 29 if len(text) == 1 else 22
    scale = high / (GRID + 2 * ROOM) * FINE
    font = font_at(size * scale)
    wide = max(GRID, font.getlength(text) / scale + 34)
    sheet, r, sink = Sheet(wide, high), wide, 5 * down
    sheet.draw([(9, 4), (r - 9, 4), (r - 3, 10), (r - 3, 54), (r - 9, 60), (9, 60), (3, 54), (3, 10)])
    gap = [(12, 6.5), (r - 12, 6.5), (r - 7, 11), (r - 7, 48), (r - 12, 53), (12, 53), (7, 48), (7, 11)]
    sheet.cut(gap)
    sheet.draw([(14, 8 + sink), (r - 14, 8 + sink), (r - 10, 12 + sink), (r - 10, 41 + sink), (r - 14, 45 + sink), (14, 45 + sink), (10, 41 + sink), (10, 12 + sink)])
    letters = sheet.letters(text, font, r / 2, 26.5 + sink)
    sheet.metal = Image.composite(Image.new("L", sheet.fine), sheet.metal, letters)
    light = Image.new("L", sheet.fine)
    ImageDraw.Draw(light).polygon(list(sheet.at(gap)), round(255 * down))
    light.paste(0, (0, 0), letters)
    return sheet.picture(light if down else None, accent)


def gamepad(high, stick, pressed, accent):
    """The gamepad of our icons with a stick that moves. `stick` is from 0 to 1 up, `pressed` the names of the buttons that are down."""
    sheet = Sheet(GRID, high)
    light = Image.new("L", sheet.fine)
    sheet.draw(PAD)
    x, y = STICK
    sheet.cut(ring(10, 8.6, x, y))
    cap = ring(10, 5.9, x, y - 4.6 * stick)
    sheet.draw(cap)
    if stick > 0:
        top = ring(10, 4.6, x, y - 4.6 * stick)
        sheet.cut(top)
        ImageDraw.Draw(light).polygon(list(sheet.at(top)), round(255 * stick))
    for name, (bx, by) in BUTTONS.items():
        hole = ring(8, 4.6 if name in pressed else 3.1, bx, by)
        sheet.cut(hole)
        if name in pressed:
            ImageDraw.Draw(light).polygon(list(sheet.at(ring(8, 3.8, bx, by))), 255)
    return sheet.picture(light, accent)
