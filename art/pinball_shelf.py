"""The wall unit at the right of the page PINBALL (around 1975): a shelf of walnut with hi-fi units, books, plants and lamps; every control stands in its own compartment."""
import math
import random

import pinball_art as A
from pinball_art import BRASS, CHROME, CREAM, GOLD, INK, OLIVE, ORANGE, RUST, WALNUT, mix

X, WIDE = 1016, 264                     # the shelf on the page
IN0, IN1 = 1026, 1270                   # inside, between the posts
BOARDS = [2, 150, 225, 300, 375, 450, 525, 618]         # upper edges of the boards
THICK = 9
SILVER, TEAL, PLUM = (190, 182, 168), (52, 104, 100), (112, 44, 66)
UNIT = (1030, 172)                      # x and width of a hi-fi unit


def shade(g, draw, strength=0.6, blur=4):
    g.layer(draw, INK, strength, blur)


def solid(g, x, y, w, h, c, r=2):
    """Something with an outline, light from the upper left"""
    g.box(x, y, w, h, c, INK, r, 1.4)
    g.layer(lambda m: m.box(x + 1.5, y + 1.5, w - 3, 2.2, 255, r=1), (255, 250, 235), 0.4)
    g.layer(lambda m: m.box(x + w * 0.72, y + 2, w * 0.28 - 2, h - 4, 255, r=1), INK, 0.22, 2)


def books(g, x, base, seed, end):
    """A row of books from x to end; the last one leans"""
    rnd = random.Random(seed)
    colours = [RUST, OLIVE, GOLD, PLUM, TEAL, CREAM, ORANGE, (120, 66, 40)]
    rnd.shuffle(colours)
    i = 0
    while x < end - 13:
        w, h, c = rnd.choice((9, 11, 13)), rnd.randint(43, 57), colours[i % 8]
        solid(g, x, base - h, w, h, c)
        ink = mix(c, INK, 0.55) if sum(c) > 380 else mix(c, CREAM, 0.6)
        for y in (6, 9, h - 9):
            g.line([(x + 2.4, base - h + y), (x + w - 2.4, base - h + y)], ink, 1)
        g.box(x + w / 2 - 1.6, base - h + 15, 3.2, h - 31, ink)
        x, i = x + w, i + 1
    c = colours[i % 8]
    q = [(x + 1, base - 48), (x + 9, base - 50), (x + 17, base), (x + 9, base)]
    g.poly(q, c)
    g.line(q + q[:1], INK, 1.4)
    g.line([(x + 5, base - 40), (x + 11, base - 10)], mix(c, CREAM, 0.6), 1.2)


def lava(g, x, base):
    """A lava lamp"""
    foot = [(x - 12, base), (x - 7, base - 15), (x + 7, base - 15), (x + 12, base)]
    glass = [(x - 7, base - 15), (x - 9.5, base - 26), (x - 5, base - 54), (x + 5, base - 54), (x + 9.5, base - 26), (x + 7, base - 15)]
    g.layer(lambda m: m.oval(x, base - 34, 26, 255, 32), (255, 120, 40), 0.55, 9, add=True)
    g.poly(glass, (196, 70, 26))
    g.layer(lambda m: m.oval(x, base - 22, 8, 255, 12), (255, 214, 90), 0.9, 4)
    for bx, by, a, b in ((-1, -21, 6, 4.5), (2, -32, 3.6, 4.6), (-2, -41, 2.8, 3.6), (1, -49, 1.8, 2)):
        g.oval(x + bx, base + by, a, (255, 226, 120), b)
    g.line(glass, INK, 1.5)
    g.line([(x - 6, base - 27), (x - 3, base - 50)], (255, 240, 200), 1.2)
    for q in (foot, [(x - 5.5, base - 54), (x - 3.5, base - 62), (x + 3.5, base - 62), (x + 5.5, base - 54)]):
        g.poly(q, BRASS)
        g.line(q + q[:1], INK, 1.4)
    g.line([(x - 8, base - 3), (x - 5, base - 13)], (255, 240, 200), 1.6)


def cactus(g, x, base):
    pot = [(x - 9, base - 14), (x + 9, base - 14), (x + 6.5, base), (x - 6.5, base)]
    for pts, w in (([(x, base - 14), (x, base - 38)], 11), ([(x - 1, base - 22), (x - 10, base - 23), (x - 10, base - 31)], 6)):
        g.line(pts, INK, w + 2.6)
        g.line(pts, (84, 112, 56), w)
        g.line([(a - w * .2, b) for a, b in pts], (130, 152, 82), w * .22)
    for k in range(6):
        g.line([(x + 1.6, base - 19 - 3.6 * k), (x + 3.4, base - 20.4 - 3.6 * k)], CREAM, 0.8)
    g.oval(x, base - 45, 3.4, (226, 84, 70), edge=INK)
    g.poly(pot, RUST)
    g.line(pot + pot[:1], INK, 1.4)
    g.line([(x - 8, base - 10), (x + 8, base - 10)], CREAM, 1.6)


def records(g, x, base):
    """Record sleeves; the one in front has the rainbow of the time"""
    for k, c in enumerate((TEAL, GOLD, PLUM, OLIVE)):
        solid(g, x + 13 - 4 * k, base - 57 + 1.2 * k, 44, 57 - 1.2 * k, c, 1)
    solid(g, x - 3, base - 52, 52, 52, (240, 222, 184), 1)
    cx, cy = x + 23, base - 9
    for r, c in ((21, RUST), (17, ORANGE), (13, GOLD), (9, OLIVE)):
        g.poly([(cx + r * math.cos(math.radians(a)), cy - r * math.sin(math.radians(a))) for a in range(0, 181, 6)], c)
    g.poly([(cx + 5 * math.cos(math.radians(a)), cy - 5 * math.sin(math.radians(a))) for a in range(0, 181, 6)], (240, 222, 184))
    g.text(cx, base - 42, "FUNK", 14, RUST, style="Black")


def globe(g, x, base):
    cy, r = base - 33, 21
    g.line([(x + 25 * math.cos(math.radians(a)), cy + 25 * math.sin(math.radians(a))) for a in range(-70, 111, 8)], INK, 4.6)
    g.line([(x + 25 * math.cos(math.radians(a)), cy + 25 * math.sin(math.radians(a))) for a in range(-70, 111, 8)], BRASS, 2.4)
    g.oval(x, cy, r, (70, 122, 124), edge=INK, w=1.5)
    for land in ([(-12, -13), (-3, -16), (1, -9), (-4, -4), (-8, 1), (-13, -3)], [(-6, 3), (1, 5), (0, 12), (-4, 17), (-7, 9)], [(7, -15), (14, -11), (18, -1), (12, 3), (7, -3)], [(10, 7), (15, 6), (12, 13)]):
        g.poly([(x + a, cy + b) for a, b in land], (204, 168, 92))
    g.layer(lambda m: m.oval(x + 9, cy + 8, 17, 255), INK, 0.3, 7)
    g.layer(lambda m: m.oval(x - 8, cy - 9, 6, 255, 4), (255, 250, 230), 0.6, 2)
    g.oval(x, cy, r, None, edge=INK, w=1.5)
    g.line([(x, base - 8), (x, base - 3)], BRASS, 4)
    g.oval(x, base - 3, 14, (92, 54, 32), 3.2, INK)


def mushroom(g, x, base):
    """A lamp like a mushroom, switched on"""
    g.layer(lambda m: m.oval(x, base - 30, 34, 255, 30), (255, 150, 60), 0.6, 10, add=True)
    stem = [(x - 5, base - 34), (x + 5, base - 34), (x + 6, base - 10), (x + 15, base), (x - 15, base), (x - 6, base - 10)]
    g.poly(stem, (236, 122, 44))
    g.line(stem + stem[:1], INK, 1.4)
    g.layer(lambda m: m.poly([(x - 20, base - 32), (x + 20, base - 32), (x + 9, base - 20), (x - 9, base - 20)], 255), (255, 230, 150), 0.7, 3)
    cap = [(x + 25 * math.cos(math.radians(a)), base - 33 - 26 * math.sin(math.radians(a))) for a in range(0, 181, 6)]
    g.poly(cap, (238, 104, 36))
    g.layer(lambda m: m.oval(x, base - 34, 19, 255, 9), (255, 214, 110), 0.85, 4)
    g.line(cap + cap[:1], INK, 1.6)
    g.line([(x - 17, base - 46), (x - 9, base - 54)], (255, 226, 180), 2.4)


def leaves(g):
    """A plant that hangs down from the top"""
    rnd = random.Random(4)
    for way in ([(1262, 6), (1250, 22), (1256, 44), (1248, 70)], [(1266, 6), (1264, 40), (1260, 74), (1264, 112), (1258, 138)], [(1254, 6), (1228, 16), (1212, 14), (1196, 24)], [(1258, 6), (1238, 22), (1232, 40)]):
        pts = A.curve(way, 8)
        g.line(pts, (60, 78, 40), 1.8)
        for i in range(3, len(pts), 4):
            (px, py), a, s = pts[i], rnd.uniform(0.6, 2.5), rnd.uniform(6.5, 9)
            q = [(px + s * (u * math.cos(a) - v * math.sin(a)), py + s * (u * math.sin(a) + v * math.cos(a))) for u, v in ((0, 0), (0.1, -0.55), (0.6, -0.6), (1.5, 0), (0.6, 0.6), (0.1, 0.55))]
            g.poly(q, rnd.choice(((92, 118, 54), (112, 134, 62), (74, 100, 50))))
            g.line(q + q[:1], INK, 1.1)
            g.line([q[0], q[3]], (164, 176, 100), 0.8)


def unit(g, y, base, name, wood):
    """A hi-fi unit with a place for the knob at the left and a glowing window for the value"""
    x, w = UNIT
    shade(g, lambda m: m.box(x + 2, y + 3, w + 5, base - y - 1, 255), 0.7, 4)
    A.wood(g, x, y, w, base - y - 3, WALNUT, int(y))
    g.box(x, y, w, base - y - 3, None, INK, 3, 1.4)
    for fx in (x + 12, x + w - 24):
        g.box(fx, base - 3, 12, 3, INK)
    c = SILVER if wood else (58, 50, 46)
    g.box(x + 5, y + 4, w - 10, base - y - 11, c, INK, 2, 1.2)
    rnd = random.Random(int(y))
    for _ in range(150):                        # brushed metal
        a, b, n = rnd.uniform(x + 7, x + w - 40), rnd.uniform(y + 6, base - 9), rnd.uniform(8, 30)
        g.line([(a, b), (a + n, b)], mix(c, rnd.choice((INK, (255, 255, 255))), 0.09), 0.5)
    ink = INK if wood else CREAM
    for n in range(11):                         # the scale of the knob
        a = math.radians(135 + 27 * n)
        g.line([(x + 34 + q * math.cos(a), (y + base) / 2 - 2 + q * math.sin(a)) for q in (24.5, 27.5)], ink, 1.1)
    g.text(x + 66, y + 14.5, name, 15.5, ink, "lm", "Bold")
    g.box(x + 64, y + 25, w - 74, base - y - 37, (34, 16, 10), INK, 3, 1.6)
    g.layer(lambda m: m.box(x + 67, y + 28, w - 80, base - y - 43, 255, r=2), (255, 130, 40), 0.22, 3, add=True)


def knob(g, x, y, r, turn):
    shade(g, lambda m: m.oval(x + 2.5, y + 4, r + 1, 255), 0.6, 2.5)
    g.oval(x, y, r, (44, 36, 34), edge=INK, w=1.4)
    for n in range(28):
        a = math.radians(n * 360 / 28)
        g.line([(x + q * math.cos(a), y + q * math.sin(a)) for q in (r - 2.6, r - 0.6)], (92, 80, 74), 0.9)
    g.oval(x, y, r - 5, CHROME, edge=INK, w=1)
    for a0 in (225, 45):                        # the light on turned metal
        g.layer(lambda m: m.poly([(x, y)] + [(x + (r - 6) * math.cos(math.radians(a)), y + (r - 6) * math.sin(math.radians(a))) for a in range(a0 - 24, a0 + 25, 6)], 255), (255, 255, 255), 0.5, 1.4)
    a = math.radians(turn)
    g.line([(x + q * math.cos(a), y + q * math.sin(a)) for q in (r * 0.28, r - 6.5)], (206, 60, 30), 3)


NAMES = ("VOLUME", "BEAT VOLUME", "STYLE", "TABLE", "BALLS")


def shelf(g):
    """Everything that does not move; g is the large picture of the page, not yet lit"""
    A.wood(g, X, 0, WIDE, 628, mix(WALNUT, INK, 0.62), 51, True)
    for y0, y1 in zip(BOARDS, BOARDS[1:]):      # it is darker under a board and at the sides
        shade(g, lambda m: m.box(IN0, y0 + THICK, IN1 - IN0, 13, 255), 0.75, 5)
    for x in (IN0 - 2, IN1 - 8):
        shade(g, lambda m: m.box(x, 0, 10, 628, 255), 0.55, 4)
    for x in (X, IN1):
        A.wood(g, x, 0, 10, 628, mix(WALNUT, (190, 120, 70), 0.25), 60 + x, True)
        g.box(x, 0, 10, 628, None, INK, 0, 1.4)
        g.line([(x + 2.4, 0), (x + 2.4, 628)], (196, 134, 84), 0.9)
    for i, y in enumerate(BOARDS):
        A.wood(g, IN0, y, IN1 - IN0, THICK, mix(WALNUT, (190, 120, 70), 0.3), 70 + i)
        g.box(IN0, y, IN1 - IN0, THICK, None, INK, 0, 1.4)
        g.line([(IN0 + 1, y + 2), (IN1 - 1, y + 2)], (206, 146, 94), 1)
    # the pads: a drum machine
    shade(g, lambda m: m.box(1038, 22, 226, 130, 255), 0.7, 5)
    A.wood(g, 1034, 18, 226, 132, WALNUT, 81)
    g.box(1034, 18, 226, 132, None, INK, 4, 1.6)
    g.box(1041, 23, 212, 127, (206, 194, 170), INK, 3, 1.4)
    g.text(1050, 37, "PADS", 19, INK, "lm", "Black")
    for k, c in enumerate((RUST, ORANGE, GOLD, OLIVE)):
        g.box(1108, 30 + 3.6 * k, 82, 3.6, c)
    for x, y in ((1048 + n % 4 * 51, 104 - n // 4 * 51) for n in range(8)):
        solid(g, x, y, 45, 45, (84, 58, 46), 5)
    leaves(g)
    for i, name in enumerate(NAMES):
        unit(g, BOARDS[1 + i] + THICK + 4, BOARDS[2 + i], name, i % 2 == 0)
    books(g, 1206, BOARDS[2], 3, 1256)
    lava(g, 1222, BOARDS[3])
    cactus(g, 1253, BOARDS[3])
    records(g, 1209, BOARDS[4])
    globe(g, 1238, BOARDS[5])
    mushroom(g, 1238, BOARDS[6])
    # the bonus: a clock with falling numbers
    base = BOARDS[7]
    shade(g, lambda m: m.box(1068, 548, 158, 72, 255), 0.7, 5)
    g.box(1062, 543, 158, base - 545, (226, 112, 40), INK, 13, 1.8)
    g.layer(lambda m: m.box(1070, 545.5, 140, 5, 255, r=2), (255, 236, 200), 0.6, 1)
    g.text(1141, 557, "BONUS", 13, INK, style="Black")
    g.box(1072, 566, 138, 44, (30, 24, 24), INK, 6, 1.6)
    for x in (1075, 1142):
        g.box(x, 569, 65, 38, (52, 44, 42), INK, 4, 1)
    g.line([(1075, 588), (1207, 588)], INK, 1.4)
    for fx in (1078, 1194):
        g.box(fx, base - 3, 12, 3, INK)
    books(g, 1028, base, 9, 1055)
    cactus(g, 1246, base)
