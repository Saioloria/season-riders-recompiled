import argparse
import math
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ATLAS = ROOT / "assets" / "launcher" / "icons.png"
PLATES = ROOT / "docs" / "images" / "icons"
LAUNCHER = ("barn", "picture", "bell", "stirrup", "brush", "rosette", "signpost", "disc", "play", "save", "gear", "cross", "download", "folder", "plus", "sun", "tick")

GRID = 64
TURN = math.radians(-7)
LEAN = 0.10
SHINE = 1.4
SAMPLES = 8
EDGE = ((0.0, "ffffff"), (1.0, "e8ecf4"))
SILVER = ((0.0, "ffffff"), (0.36, "b3bccb"), (0.495, "6f7990"), (0.53, "7b859b"), (0.70, "b4bccb"), (1.0, "f6f8fb"))
FROM, TO = GRID * 0.08, GRID * 0.94

WHEELS = ROOT / "assets" / "wheel"
WHEEL_ORDER = ("map", "book", "shoe", "rosette", "menu", "question", "save", "helmet")
WHEEL, WHEEL_INNER, WHEEL_OUTER, WHEEL_CHOSEN, WHEEL_GAP, WHEEL_ICON = 512, 98, 206, 224, 3.5, 66

BARS = ROOT / "assets" / "bar"
BAR = ("heart", "moon", "brush", "apple", "drop", "question", "bag", "rosette", "book", "helmet", "shoe", "menu", "snow", "unfold", "save")
BAR_SIZE = 96

PLATE = 96
PLATE_SHAPE = ((9, 0), (96, 0), (96, 87), (87, 96), (0, 96), (0, 9))
PLATE_COLOR = "05070d"
INSIDE = 60
FADED = 0.38


def leaned(point):
    x, y = point[0] - 32, (point[1] - 32) * (1 - LEAN / 2 + LEAN * point[0] / GRID)
    return 32 + x * math.cos(TURN) - y * math.sin(TURN), 32 + x * math.sin(TURN) + y * math.cos(TURN)


def ring(count, radius, x=32, y=32, turn=0.0, uneven=0.0):
    points = []
    for i in range(count):
        angle, reach = (i + turn) / count * math.tau, radius * (1 + uneven * math.sin(i * 2.7 + 1))
        points.append((x + math.cos(angle) * reach, y + math.sin(angle) * reach))
    return points


def star(teeth, inner, outer, x, y):
    return [(x + math.cos(i / teeth / 2 * math.tau) * (inner if i % 2 else outer),
             y + math.sin(i / teeth / 2 * math.tau) * (inner if i % 2 else outer)) for i in range(teeth * 2)]


def stroke(points, width):
    count, left, right = len(points), [], []
    normals = []
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        length = math.hypot(bx - ax, by - ay)
        normals.append(((ay - by) / length, (bx - ax) / length))
    for i, (x, y) in enumerate(points):
        ax, ay = normals[max(i - 1, 0)]
        bx, by = normals[min(i, count - 2)]
        mx, my = ax + bx, ay + by
        size = width / 2 * 2 / (mx * mx + my * my)
        left.append((x + mx * size, y + my * size))
        right.append((x - mx * size, y - my * size))
    return left + right[::-1]


class Icon:
    def __init__(self):
        self.layers = []

    def draw(self, *shapes):
        self.layers += [(True, [leaned(p) for p in shape]) for shape in shapes]
        return self

    def cut(self, *shapes):
        self.layers += [(False, [leaned(p) for p in shape]) for shape in shapes]
        return self

    def draw_line(self, points, width):
        self.layers.append((True, stroke([leaned(p) for p in points], width)))
        return self

    def cut_line(self, points, width):
        self.layers.append((False, stroke([leaned(p) for p in points], width)))
        return self


def signpost():
    icon = Icon().draw([(28.5, 1), (35.5, 1), (36, 63), (28, 63)])
    icon.cut([(18, 5), (56, 5), (64, 16.5), (56, 30.5), (18, 30.5)], [(46, 30), (8, 30), (0, 41), (8, 53), (46, 53)])
    icon.draw([(20.5, 7.5), (54.5, 7.5), (61, 16.8), (54.5, 26.3), (20.5, 26.3)])
    icon.draw([(43.5, 32.5), (9.5, 32.5), (3, 41.3), (9.5, 50.5), (43.5, 50.5)])
    return icon.cut_line([(27, 17), (50, 17)], 2.8).cut_line([(14, 41.5), (37, 41.5)], 2.8)


def picture():
    icon = Icon().draw([(4, 9), (60, 9), (60, 56), (4, 56)])
    icon.cut([(9.5, 14.5), (54.5, 14.5), (54.5, 50.5), (9.5, 50.5)])
    icon.draw([(9.5, 45.5), (23, 27), (32, 38.5), (41.5, 24), (54.5, 44), (54.5, 50.5), (9.5, 50.5)])
    return icon.draw(ring(8, 4.9, 18.5, 22, 0.4))


def sun():
    return Icon().draw(star(9, 17, 30.5, 32, 32)).cut(ring(20, 16.5)).draw(ring(18, 12))


def play():
    return Icon().draw([(12, 6), (18, 5), (58, 29), (58, 35), (18, 59), (12, 58)])


def bell():
    icon = Icon().draw([(28, 4), (36, 4), (37, 11), (46, 16), (51, 27), (52, 40), (59, 48), (58, 53), (6, 53), (5, 48),
                        (12, 40), (13, 27), (18, 16), (27, 11)])
    icon.draw([(23, 56), (41, 56), (37, 63), (27, 63)])
    return icon.cut_line([(8, 44), (56, 44)], 2.8)


def stirrup():
    icon = Icon().draw([(24, 2), (40, 2), (41, 13), (50, 25), (55, 47), (62, 48), (62, 61), (2, 61), (2, 48), (9, 47),
                        (14, 25), (23, 13)])
    icon.cut([(29, 18), (35, 18), (42.5, 28), (46.5, 47), (17.5, 47), (21.5, 28)])
    icon.cut([(28, 5.5), (36, 5.5), (36.5, 9.8), (27.5, 9.8)])
    for i in range(5):
        x = 12 + i * 9.8
        icon.cut_line([(x, 51), (x + 1.5, 58)], 2.6)
    return icon


def brush():
    icon = Icon().draw([(2, 27), (8, 15), (21, 9), (43, 9), (56, 15), (62, 27), (60, 34), (4, 34)])
    for i in range(7):
        x, bend, short = 6 + i * 7.6, (i - 3) * 0.8, i % 2 * 3
        icon.draw([(x, 38), (x + 5.5, 38), (x + 5 + bend, 57 - short), (x + 1 + bend, 58 - short)])
    return icon.cut_line([(12, 26.5), (21, 18.5), (43, 18.5), (52, 26.5)], 2.8)


def rosette():
    icon = Icon().draw([(21, 34), (11, 61), (22, 57), (29, 64), (34, 40)], [(43, 34), (54, 60), (43, 56), (36, 64), (30, 40)])
    icon.draw(star(11, 19, 25, 32, 25))
    return icon.cut(ring(9, 15.5, 32, 25, 0.3)).draw(ring(9, 12.3, 32, 25, 0.3))


def barn():
    icon = Icon().draw([(2, 31), (12, 15), (31, 4), (52, 15), (62, 31), (57, 34), (57, 61), (7, 61), (7, 34)])
    icon.cut_line([(8, 30), (16, 18.5), (31.5, 9.5), (48, 18.5), (56, 30)], 2.6)
    icon.cut([(19, 35), (45, 35), (45, 62), (19, 62)], ring(6, 5.2, 32, 24, 0.5))
    icon.draw([(22.5, 38.5), (41.5, 38.5), (41.5, 61), (22.5, 61)])
    return icon.cut_line([(23, 39), (41, 61)], 2.8).cut_line([(41, 39), (23, 61)], 2.8)


def save():
    icon = Icon().draw([(5, 8), (48, 8), (59, 19), (59, 58), (5, 58)])
    icon.cut([(16, 8), (42, 8), (42, 24.5), (16, 24.5)], [(13, 34), (51, 34), (51, 58), (13, 58)])
    icon.draw([(32, 11), (39, 11), (39, 21.5), (32, 21.5)], [(16.5, 37.5), (47.5, 37.5), (47.5, 58), (16.5, 58)])
    return icon.cut_line([(21, 44.5), (43, 44.5)], 2.6).cut_line([(21, 51.5), (43, 51.5)], 2.6)


def gear():
    points = []
    for i in range(8):
        middle = i / 8 * math.tau
        points += [(32 + math.cos(middle + d) * r, 32 + math.sin(middle + d) * r)
                   for d, r in ((-0.27, 21), (-0.17, 30), (0.17, 30), (0.27, 21))]
    return Icon().draw(points).cut(ring(8, 10.5, 32, 32, 0.5))


def cross():
    return Icon().draw([(8, 13), (14, 7), (32, 23.5), (50, 7), (57, 13.5), (40.5, 32), (57, 50.5), (50.5, 57), (32, 40.5),
                        (13.5, 57), (7, 50.5), (23.5, 32)])


def tick():
    return Icon().draw([(6, 35), (15, 26), (26, 36.5), (49, 9), (59, 17), (27.5, 55)])


def plus():
    return Icon().draw([(24, 5), (40, 5), (40, 23.5), (59, 23.5), (59, 40.5), (40, 40.5), (40, 59), (24, 59), (24, 40.5), (5, 40.5),
                        (5, 23.5), (24, 23.5)])


def disc():
    icon = Icon().draw(ring(18, 29, 32, 32, 0.2, 0.018)).cut(ring(9, 11.5, 32, 32, 0.4)).draw(ring(9, 8.8, 32, 32, 0.4))
    icon.cut(ring(6, 3.8))
    return icon.cut_line([(43, 14.5), (48, 19), (51, 25)], 3).cut_line([(21, 49.5), (16, 45), (13, 39)], 3)


def folder():
    icon = Icon().draw([(4, 11), (25, 11), (30, 18), (59, 18), (59, 25), (4, 25)])
    icon.draw([(4, 28), (60, 28), (60, 56), (4, 56)])
    return icon.cut(ring(8, 9.5, 32, 42, 0.4)).draw(ring(8, 6.6, 32, 42, 0.4)).cut([(28.5, 34), (35.5, 34), (34, 43), (30, 43)])


def download():
    icon = Icon().draw([(25, 2), (39, 2), (39.5, 23), (52.5, 23), (32, 45), (11.5, 23), (24.5, 23)])
    return icon.draw([(3, 41), (11.5, 41), (12.5, 52), (51.5, 52), (52.5, 41), (61, 41), (60, 61), (4, 61)])


def pad():
    icon = Icon().draw([(13, 14), (24, 11), (28, 16), (36, 16), (40, 11), (51, 14), (57.5, 24), (63, 46), (59, 55), (51, 55),
                        (42, 43.5), (22, 43.5), (13, 55), (5, 55), (1, 46), (6.5, 24)])
    icon.cut_line([(12.5, 28), (25.5, 28)], 4).cut_line([(19, 21.5), (19, 34.5)], 4)
    return icon.cut(*(ring(6, 2.7, 45 + x, 28 + y, 0.5) for x, y in ((0, -6), (6, 0), (0, 6), (-6, 0))))


def wheel():
    icon, wide = Icon(), math.tau / 16
    for i in range(8):
        middle = (i - 2) / 8 * math.tau
        inner, outer = (20, 33.5) if i == 0 else (15, 27)
        gap_in, gap_out = 1.7 / inner, 1.7 / outer
        corners = [(-wide + gap_in, inner), (-wide + gap_out, outer), (wide - gap_out, outer), (wide - gap_in, inner)]
        icon.draw([(32 + math.cos(middle + a) * r, 35.5 + math.sin(middle + a) * r) for a, r in corners])
    return icon.draw([(32, 22.5), (39, 33), (38, 40), (32, 43.5), (26, 40), (25, 33)])


def globe():
    icon = Icon().draw(ring(14, 30, 32, 32, 0.5))
    icon.cut_line([(1, 32), (63, 32)], 2.8).cut_line([(32, 1), (32, 63)], 2.8)
    icon.cut_line([(29, 1), (18, 16), (15, 32), (18, 48), (29, 63)], 2.8)
    return icon.cut_line([(35, 1), (46, 16), (49, 32), (46, 48), (35, 63)], 2.8)


def clock():
    icon = Icon().draw([(25, 1), (39, 1), (39, 6), (25, 6)], ring(14, 27.5, 32, 35.5, 0.5))
    icon.cut(ring(14, 20.5, 32, 35.5, 0.5))
    return icon.draw_line([(32, 20.5), (32, 36.5), (42, 43)], 5.4)


def snow():
    icon = Icon()
    for i in range(6):
        x, y = math.sin(i / 6 * math.tau), -math.cos(i / 6 * math.tau)
        at = lambda along, aside: (32 + x * along - y * aside, 32 + y * along + x * aside)
        icon.draw_line([at(0, 0), at(30, 0)], 5.2)
        icon.draw_line([at(26, -8.5), at(17, 0), at(26, 8.5)], 4)
    return icon


def hammer():
    icon = Icon().draw([(27.5, 20), (37.5, 20), (39.5, 63), (28.5, 63)])
    icon.cut([(4, 0), (60, 0), (60, 28.5), (4, 28.5)])
    icon.draw([(5, 8), (12, 4), (44, 4), (52, 8), (61, 19), (57, 22), (46, 17), (42, 25), (22, 25), (19, 21), (12, 21), (5, 25)])
    return icon.cut_line([(18, 4), (18, 25)], 2.8)


def book():
    icon = Icon().draw([(2, 9), (27, 11), (32, 15), (37, 11), (62, 9), (62, 53), (37, 55), (32, 60), (27, 55), (2, 53)])
    icon.cut_line([(32, 15), (32, 61)], 2.8)
    for y in (20, 30, 40):
        icon.cut_line([(8.5, y), (25, y + 2)], 2.8).cut_line([(39, y + 2), (55.5, y)], 2.8)
    return icon


def compare():
    icon = Icon().draw([(2, 9), (28.5, 9), (25.5, 20), (30, 31), (25, 43), (28.5, 56), (2, 56)])
    icon.cut([(7.5, 14.5), (21.5, 14.5), (20, 21), (24, 31), (19.5, 42), (21.8, 50.5), (7.5, 50.5)])
    return icon.draw([(35.5, 9), (62, 9), (62, 56), (35.5, 56), (32, 43), (37, 31), (32.5, 20)])


def screen():
    icon = Icon().draw([(2, 7), (62, 7), (62, 47), (2, 47)], [(26, 50), (38, 50), (43, 60), (21, 60)])
    icon.cut([(7.5, 12.5), (56.5, 12.5), (56.5, 41.5), (7.5, 41.5)])
    icon.draw_line([(13, 25), (13, 17), (22, 17)], 3.6).draw_line([(51, 29), (51, 37), (42, 37)], 3.6)
    return icon.draw_line([(14, 18), (25, 24.5)], 3.6).draw_line([(50, 36), (39, 29.5)], 3.6)


def key():
    icon = Icon().draw([(9, 4), (55, 4), (61, 10), (61, 54), (55, 60), (9, 60), (3, 54), (3, 10)])
    icon.cut([(13, 8), (51, 8), (55, 12), (55, 43), (51, 47), (13, 47), (9, 43), (9, 12)])
    icon.draw([(15, 11), (49, 11), (52, 14), (52, 41), (49, 44), (15, 44), (12, 41), (12, 14)])
    return icon.cut([(32, 16), (43, 28), (35.5, 28), (35.5, 39), (28.5, 39), (28.5, 28), (21, 28)])


def switch():
    icon = Icon().draw([(13, 14), (51, 14), (63, 26), (63, 38), (51, 50), (13, 50), (1, 38), (1, 26)])
    icon.cut([(15, 19), (49, 19), (57.5, 27.5), (57.5, 36.5), (49, 45), (15, 45), (6.5, 36.5), (6.5, 27.5)])
    return icon.draw(ring(8, 9.6, 45, 32, 0.5))


def map():
    icon = Icon().draw([(3, 12), (21, 6), (21, 52), (3, 58)], [(24, 6), (40, 12), (40, 58), (24, 52)], [(43, 12), (61, 6), (61, 52), (43, 58)])
    return icon.cut_line([(8, 46), (16, 32), (30, 36), (34, 24)], 3.2).cut_line([(47, 17), (56, 28)], 3.4).cut_line([(56, 16), (47, 29)], 3.4)


def helmet():
    icon = Icon().draw([(6, 38), (8, 24), (17, 12), (31, 7), (45, 11), (54, 22), (57, 36), (63, 41), (62, 46), (45, 43), (6, 44)])
    icon.draw([(12, 47), (20, 47), (27, 60), (22, 62)], [(36, 46), (43, 46), (31, 62), (25, 62)])
    return icon.cut_line([(31, 8), (29, 24), (30, 40)], 2.8)


def shoe():
    icon = Icon().draw([(6, 6), (18, 4), (20, 11), (18, 25), (20, 37), (26, 44), (37, 44), (43, 37), (45, 25), (43, 11), (45, 4), (57, 6),
                        (60, 25), (56, 43), (45, 57), (37, 61), (26, 61), (18, 57), (7, 43), (3, 25)])
    for points in ([(11, 15), (11, 22)], [(11.5, 30), (13.5, 37)], [(20, 47), (25, 52)], [(43, 47), (38, 52)], [(51.5, 30), (49.5, 37)], [(52, 15), (52, 22)]):
        icon.cut_line(points, 3)
    return icon


def question():
    icon = Icon().draw([(13, 20), (15, 9), (25, 2), (40, 2), (50, 9), (52, 21), (47, 30), (38, 36), (38, 43), (26, 43), (26, 31), (36, 25),
                        (40, 19), (37, 13), (28, 13), (25, 20)])
    return icon.draw([(26, 48), (38, 48), (38, 61), (26, 61)])


def menu():
    return Icon().draw([(5, 9), (59, 9), (59, 20), (5, 20)], [(5, 27), (59, 27), (59, 38), (5, 38)], [(5, 45), (59, 45), (59, 56), (5, 56)])


def heart():
    return Icon().draw([(32, 16), (39, 6), (50, 4), (60, 12), (62, 25), (56, 38), (32, 61), (8, 38), (2, 25), (4, 12), (14, 4), (25, 6)]).cut_line(
        [(47, 13), (53, 19), (53, 27)], 3.4)


def drop():
    return Icon().draw([(32, 1), (44, 19), (53, 34), (54, 46), (46, 57), (32, 62), (18, 57), (10, 46), (11, 34), (20, 19)]).cut_line(
        [(19, 41), (22, 49), (30, 54)], 3.4)


def apple():
    icon = Icon().draw([(32, 20), (42, 15), (54, 18), (61, 29), (59, 44), (50, 57), (40, 62), (32, 59), (24, 62), (14, 57), (5, 44), (3, 29), (10, 18), (22, 15)])
    icon.draw([(34, 13), (37, 4), (48, 0), (47, 9)])
    return icon.cut_line([(32, 21), (30, 12), (25, 4)], 7).draw_line([(32, 21), (30, 12), (26, 5)], 3.4).cut_line([(11, 33), (13, 43)], 3.4)


def moon():
    return Icon().draw([(36, 2), (24, 5), (11, 15), (5, 30), (9, 46), (20, 57), (35, 62), (50, 57), (60, 45), (47, 47), (34, 41), (27, 29), (28, 14)])


def bag():
    icon = Icon().draw([(21, 14), (21, 5), (27, 1), (37, 1), (43, 5), (43, 14), (52, 20), (58, 34), (58, 60), (6, 60), (6, 34), (12, 20)])
    icon.cut([(26, 12), (26, 7), (29, 5.5), (35, 5.5), (38, 7), (38, 12)])
    return icon.cut_line([(7, 34), (25, 36)], 2.8).cut_line([(39, 36), (57, 34)], 2.8).cut([(24, 31), (40, 31), (40, 44), (24, 44)]).draw([(27, 34), (37, 34), (37, 41), (27, 41)])


def unfold():
    return Icon().draw([(32, 12), (60, 40), (51, 49), (32, 30), (13, 49), (4, 40)])


ICONS = {f.__name__: f for f in (barn, picture, bell, stirrup, brush, rosette, signpost, disc, play, save, gear, cross, tick, plus, download, folder, sun,
                                 pad, wheel, globe, clock, snow, hammer, book, compare, screen, key, switch, map, helmet, shoe, question, menu,
                                 heart, drop, apple, moon, bag, unfold)}


def coverage(points, size, scale):
    rows = {}
    points = [(x * scale, y * scale) for x, y in points]
    edges = list(zip(points, points[1:] + points[:1]))
    first = max(math.floor(min(p[1] for p in points) * SAMPLES), 0)
    last = min(math.ceil(max(p[1] for p in points) * SAMPLES), size * SAMPLES)
    for line in range(first, last):
        y = (line + 0.5) / SAMPLES
        hits = []
        for (ax, ay), (bx, by) in edges:
            if (ay <= y) != (by <= y):
                hits.append((ax + (y - ay) / (by - ay) * (bx - ax), 1 if by > ay else -1))
        hits.sort()
        row, inside = rows.setdefault(line // SAMPLES, [0.0] * size), 0
        for (start, way), (end, _) in zip(hits, hits[1:]):
            inside += way
            start, stop = max(start, 0.0), min(end, float(size))
            if not inside or stop <= start:
                continue
            for x in range(int(start), min(int(stop) + 1, size)):
                row[x] += max(min(stop, x + 1) - max(start, x), 0.0) / SAMPLES
    return rows


def alpha_of(icon, size):
    alpha = [[0.0] * size for _ in range(size)]
    for drawn, points in icon.layers:
        for y, row in coverage(points, size, size / GRID).items():
            line = alpha[y]
            for x, part in enumerate(row):
                if part:
                    part = min(part, 1.0)
                    line[x] = part + line[x] * (1 - part) if drawn else line[x] * (1 - part)
    return alpha


def color_at(stops, y):
    place = min(max((y - FROM) / (TO - FROM), 0.0), 1.0)
    for (a, low), (b, high) in zip(stops, stops[1:]):
        if place <= b:
            part = (place - a) / (b - a)
            return [int(low[i:i + 2], 16) * (1 - part) + int(high[i:i + 2], 16) * part for i in (0, 2, 4)]
    return [int(stops[-1][1][i:i + 2], 16) for i in (0, 2, 4)]


def paint(icon, size):
    alpha, shift = alpha_of(icon, size), SHINE * size / GRID
    whole, part = int(shift), shift - int(shift)
    above = lambda y, x: alpha[y][x] if y >= 0 else 0.0
    rows = []
    for y in range(size):
        edge, silver = (color_at(stops, (y + 0.5) * GRID / size) for stops in (EDGE, SILVER))
        row = bytearray()
        for x in range(size):
            shape = alpha[y][x]
            body = shape * (above(y - whole, x) * (1 - part) + above(y - whole - 1, x) * part)
            total = body + shape * (1 - body)
            row += bytes(round((silver[i] * body + edge[i] * shape * (1 - body)) / total) if total else 0 for i in range(3))
            row.append(round(total * 255))
        rows.append(row)
    return rows


def write_png(path, rows):
    width, height = len(rows[0]) // 4, len(rows)
    chunk = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    data = zlib.compress(b"".join(b"\0" + bytes(row) for row in rows), 9)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
                     + chunk(b"IDAT", data) + chunk(b"IEND", b""))


def write_atlas(path, names, size):
    pictures = [paint(ICONS[name](), size) for name in names]
    write_png(path, [b"".join(picture[y] for picture in pictures) for y in range(size)])


def blend(rows, polygon, color):
    size = len(rows)
    low, high = min(p[1] for p in polygon), max(p[1] for p in polygon)
    for y, row in coverage(polygon, size, 1).items():
        red, green, blue, strength = color((y + 0.5 - low) / (high - low))
        for x, part in enumerate(row):
            if part:
                mix(rows[y], x, (red, green, blue), min(part, 1.0) * strength)


def mix(row, x, color, alpha):
    under = row[x * 4 + 3] / 255 * (1 - alpha)
    total = alpha + under
    for i in range(3):
        row[x * 4 + i] = round((color[i] * alpha + row[x * 4 + i] * under) / total)
    row[x * 4 + 3] = round(total * 255)


def stamp(rows, icon, left, top, size, color=None, strength=1.0):
    for y, source in enumerate(paint(icon, size)):
        for x in range(size):
            if source[x * 4 + 3]:
                mix(rows[top + y], left + x, color or source[x * 4:x * 4 + 3], source[x * 4 + 3] / 255 * strength)


def segment(number, outer):
    points, wide, middle = [], math.tau / len(WHEEL_ORDER) / 2, (number / len(WHEEL_ORDER) - 0.25) * math.tau
    for angle, reach in ((-wide, WHEEL_INNER), (-wide, outer), (wide, outer), (wide, WHEEL_INNER)):
        angle -= math.copysign(WHEEL_GAP / reach, angle)
        points.append((WHEEL / 2 + math.cos(middle + angle) * reach, WHEEL / 2 + math.sin(middle + angle) * reach))
    return points, middle


def write_wheel():
    WHEELS.mkdir(parents=True, exist_ok=True)
    dark, bright = (lambda part: (10, 13, 24, 0.88)), (lambda part: (255 - 57 * part, 255 - 49 * part, 255 - 36 * part, 1.0))
    base = [bytearray(WHEEL * 4) for _ in range(WHEEL)]
    blend(base, ring(16, WHEEL_INNER - WHEEL_GAP * 2, WHEEL / 2, WHEEL / 2, 0.5), dark)
    for number, name in enumerate(WHEEL_ORDER):
        chosen = [bytearray(WHEEL * 4) for _ in range(WHEEL)]
        for rows, outer, color in ((base, WHEEL_OUTER, dark), (chosen, WHEEL_CHOSEN, bright)):
            polygon, middle = segment(number, outer)
            blend(rows, polygon, color)
            reach = (WHEEL_INNER + outer * math.cos(math.pi / len(WHEEL_ORDER))) / 2
            left, top = (round(WHEEL / 2 + f(middle) * reach - WHEEL_ICON / 2) for f in (math.cos, math.sin))
            stamp(rows, ICONS[name](), left, top, WHEEL_ICON, *(() if rows is base else ((11, 14, 24), 1.0)))
        write_png(WHEELS / f"wheel_{number}.png", chosen)
    write_png(WHEELS / "wheel_base.png", base)


def write_bar():
    BARS.mkdir(parents=True, exist_ok=True)
    for name in BAR:
        for ending, color in (("", ()), ("_dark", ((11, 14, 24), 1.0))):
            rows = [bytearray(BAR_SIZE * 4) for _ in range(BAR_SIZE)]
            stamp(rows, ICONS[name](), 0, 0, BAR_SIZE, *color)
            write_png(BARS / f"bar_{name}{ending}.png", rows)


def outline(points):
    return "M" + "L".join(f"{x:.2f} {y:.2f}".replace(".00", "") for x, y in points) + "z"


def gradient(name, stops):
    parts = "".join(f'<stop offset="{place:g}" stop-color="#{color}"/>' for place, color in stops)
    return f'<linearGradient id="{name}" gradientUnits="userSpaceOnUse" x1="0" y1="{FROM:g}" x2="0" y2="{TO:g}">{parts}</linearGradient>'


def shape_mask(icon):
    paths = "".join(f'<path fill="#{"fff" if drawn else "000"}" d="{outline(points)}"/>' for drawn, points in icon.layers)
    return f'<mask id="shape" maskUnits="userSpaceOnUse" x="-4" y="-4" width="72" height="72">{paths}</mask>'


def silver(icon):
    area = '<path fill="url(#{})" d="M-4-4h72v72H-4z"/>'
    return (f'<defs>{gradient("edge", EDGE)}{gradient("silver", SILVER)}{shape_mask(icon)}</defs>',
            f'<g mask="url(#shape)">{area.format("edge")}<g mask="url(#shape)" transform="translate(0 {SHINE})">'
            f'<g transform="translate(0 -{SHINE})">{area.format("silver")}</g></g></g>')


def write_plate(path, name, faded):
    defs, body = silver(ICONS[name]())
    margin, scale = (PLATE - INSIDE) / 2, INSIDE / GRID
    opacity = f' opacity="{FADED}"' if faded else ""
    path.write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {PLATE} {PLATE}" width="{PLATE}" height="{PLATE}">{defs}'
                    f'<g{opacity}><path fill="#{PLATE_COLOR}" d="{outline(PLATE_SHAPE)}"/>'
                    f'<g transform="translate({margin:g} {margin:g}) scale({scale:g})">{body}</g></g></svg>\n', encoding="utf-8", newline="\n")


def main():
    parser = argparse.ArgumentParser(description="Draws our icons: silver, cut from straight edges, all tilted alike.")
    parser.add_argument("--sheet", type=Path, help="write a picture with all icons there and nothing else")
    parser.add_argument("--size", type=int, default=128, help="size of an icon on the sheet")
    options = parser.parse_args()
    if options.sheet:
        write_atlas(options.sheet, ICONS, options.size)
        print(f"{len(ICONS)} icons: {', '.join(ICONS)}")
        return 0
    write_atlas(ATLAS, LAUNCHER, 256)
    dot = alpha_of(Icon().draw(ring(18, 31)), 64)
    write_png(ATLAS.with_name("dot.png"), [b"".join(bytes((255, 255, 255, round(part * 255))) for part in row) for row in dot])
    write_wheel()
    write_bar()
    PLATES.mkdir(parents=True, exist_ok=True)
    for name in ICONS:
        write_plate(PLATES / f"{name}.svg", name, False)
        write_plate(PLATES / f"{name}-soon.svg", name, True)
    print(f"{ATLAS.relative_to(ROOT)}: {len(LAUNCHER)} icons, {PLATES.relative_to(ROOT)}: {len(ICONS)} icons in two versions")
    return 0


if __name__ == "__main__":
    sys.exit(main())
