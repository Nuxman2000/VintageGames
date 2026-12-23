"""Drawing tools and pictures of the pinball table in the look of a lounge around 1978 (user's choice: draft F, art/pinball4_draft.py).

Walnut, amber and wine red in dim lamp light: a turntable as the corner at the top left, a tape machine and an ashtray at the right.
Everything on the table is drawn flat, on the plan of pinball_table.py, and leaned back afterwards: lean(). What moves is left out of the
still picture: pinball_skin.py draws it with floor() (pieces of the picture below the balls) and above() (transparent pictures over them).
"""
import math
import os
import random

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

import pinball_table as T
from breakout_draft import FONTS
from pinball_table import curve, mirror, sides, tilt

Z = 3                                           # drawn larger, then reduced
W, H = 1280, 628
X0, Y0, MID = 10, 8, T.MID              # the table on the page
TILT, TW, TH = T.TILT, T.W, T.H
INK, CREAM, GOLD, AMBER, ORANGE, RUST = (22, 12, 10), (250, 232, 196), (240, 190, 92), (255, 168, 60), (222, 112, 44), (164, 66, 34)
WINE, WINE2, BROWN, OLIVE, BRASS, CHROME = (92, 26, 36), (112, 34, 42), (74, 42, 28), (128, 122, 52), (206, 160, 84), (214, 208, 200)
WALNUT, WALNUT2, SMOKE = (112, 66, 38), (82, 46, 26), (34, 24, 24)


def mix(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


class Pen:
    def __init__(self, img=None, x=0, y=0):
        self.img = img or Image.new("RGB", (W * Z, H * Z), SMOKE)
        self.d = ImageDraw.Draw(self.img)
        self.x, self.y = x, y

    def p(self, pts):
        return [((x + self.x) * Z, (y + self.y) * Z) for x, y in pts]

    def poly(self, pts, c):
        self.d.polygon(self.p(pts), fill=c)

    def line(self, pts, c, w):
        q = self.p(pts)
        self.d.line(q, fill=c, width=round(w * Z), joint="curve")
        for x, y in (q[0], q[-1]):
            r = w * Z / 2
            self.d.ellipse([x - r, y - r, x + r, y + r], fill=c)

    def oval(self, x, y, r, c, ry=None, edge=None, w=1):
        (a, b), (e, f) = self.p([(x - r, y - (ry or r)), (x + r, y + (ry or r))])
        self.d.ellipse([a, b, e, f], fill=c, outline=edge, width=round(w * Z))

    def box(self, x, y, w, h, c, edge=None, r=0, wide=1):
        (a, b), (e, f) = self.p([(x, y), (x + w, y + h)])
        self.d.rounded_rectangle([a, b, e, f], r * Z, fill=c, outline=edge, width=round(wide * Z))

    def text(self, x, y, s, size, c, anchor="mm", style="Bold"):
        (a, b), = self.p([(x, y)])
        self.d.text((a, b), s, font=ImageFont.truetype(os.path.join(FONTS, "TitilliumWeb-%s.ttf" % style), round(size * Z)), fill=c, anchor=anchor)

    def layer(self, draw, colour, strength, blur=0.0, add=False):
        """draw(pen) paints a mask in grey (255 = full), which lays the colour softly over the picture"""
        small = 1 if blur < 1.5 else 3          # blurred things do not need the full size
        global Z
        size = tuple(v // small for v in self.img.size)
        keep, Z = Z, Z // small
        try:
            m = Pen(Image.new("L", size, 0), self.x, self.y)
            draw(m)
            mask = m.img.filter(ImageFilter.GaussianBlur(blur * Z)) if blur else m.img
        finally:
            Z = keep
        if small > 1:
            mask = mask.resize(self.img.size, Image.BILINEAR)
        mask = mask.point(lambda v: int(v * strength))
        if add:
            self.img.paste(ImageChops.add(self.img, Image.merge("RGB", [mask.point(lambda v, k=k: v * k // 255) for k in colour])))
        else:
            self.img.paste(Image.new("RGB", self.img.size, colour), (0, 0), mask)
        self.d = ImageDraw.Draw(self.img)

    def rail(self, pts, c, w=7):
        """A round metal or lacquered bar; with a lift it is the top edge of a wall"""
        h = getattr(self, "lift", 0)
        if h:
            for k in range(h * 2):
                self.line([(x, y - k / 2) for x, y in pts], mix(INK, c, 0.10 + 0.22 * k / h / 2), w + 1)
            pts = [(x, y - h) for x, y in pts]
        self.line(pts, INK, w + 2.5)
        self.line(pts, mix(c, INK, 0.35), w)
        self.line([(x - 0.6, y - 0.8) for x, y in pts], c, w * 0.62)
        self.line([(x - 1.0, y - 1.5) for x, y in pts], mix(c, (255, 250, 235), 0.65), w * 0.2)


def wood(g, x, y, w, h, c, seed=1, across=False):
    """Walnut: long fibres of slightly different brown"""
    g.box(x, y, w, h, c)
    rnd = random.Random(seed)
    long, wide = (h, w) if across else (w, h)
    for _ in range(int(wide * 1.1)):
        q, a, n = rnd.uniform(0, wide), rnd.uniform(-60, long), rnd.uniform(50, 260)
        bend, col = rnd.uniform(-3, 3), mix(c, rnd.choice((INK, INK, (190, 120, 70))), rnd.uniform(0.05, 0.28))
        pts = [(max(0, min(long, a + n * k / 6)), max(0, min(wide, q + bend * math.sin(k / 6 * math.pi)))) for k in range(7)]
        g.d.line(g.p([(x + v, y + u) if across else (x + u, y + v) for u, v in pts] if not across else [(x + v, y + u) for u, v in pts]), fill=col, width=round(0.7 * Z))


def ramp(g, pts, c, wide=16):
    """A trough of tinted acrylic glass"""
    left, right = sides(pts, wide)
    g.layer(lambda m: m.poly(left + right[::-1], 255), mix(c, INK, 0.25), 0.78)
    l2, r2 = sides(pts, wide * 0.45)
    g.layer(lambda m: m.poly(l2 + r2[::-1], 255), mix(c, CREAM, 0.35), 0.28, 3)
    for i in range(10, len(pts) - 6, 13):
        (x, y), (u, v) = pts[i], pts[i + 1]
        n = math.hypot(u - x, v - y)
        ux, uy = (u - x) / n, (v - y) / n
        g.line([(x - uy * 7 - ux * 5, y + ux * 7 - uy * 5), (x + ux * 3, y + uy * 3), (x + uy * 7 - ux * 5, y - ux * 7 - uy * 5)], mix(c, CREAM, 0.6), 2.2)
    for q in (left, right):
        g.rail(q, BRASS, 4)


def flipper(g, x, y, length, angle, c, thick=12):
    a = math.radians(angle)

    def body(pen, col, grow, dx=0, dy=0):
        r0, r1 = thick + grow, thick * 0.58 + grow
        ex, ey, nx, ny = x + length * math.cos(a), y + length * math.sin(a), -math.sin(a), math.cos(a)
        pen.poly([(px + dx, py + dy) for px, py in ((x + nx * r0, y + ny * r0), (ex + nx * r1, ey + ny * r1), (ex - nx * r1, ey - ny * r1), (x - nx * r0, y - ny * r0))], col)
        pen.oval(x + dx, y + dy, r0, col)
        pen.oval(ex + dx, ey + dy, r1, col)
    g.layer(lambda m: body(m, 255, 1, 5, 9), INK, 0.6, 4)
    for k in range(10):
        body(g, mix(c, INK, 0.72), 1.5, 0, -k / 2)
    y -= 5
    body(g, INK, 1.5)
    body(g, mix(c, INK, 0.3), 0)
    body(g, c, -1.8, -0.5, -0.8)
    body(g, CREAM, -thick * 0.5, -0.5, -1)
    g.oval(x, y, thick * 0.34, BRASS, edge=INK)


def bumper(g, x, y, name, c, r, hit=0):
    """hit: 0 = at rest, 1-5 = pictures after a hit; the cap jumps and glows"""
    glow, jump = (0, 1, 0.8, 0.55, 0.3, 0.12)[hit], (0, -5, 2, 3, 1, 0)[hit]
    if hit:
        g.layer(lambda m: m.oval(x, y, r + 12, 255), AMBER, 0.85 * glow, 11, True)
    for k in range(20 + 2 * jump):
        g.oval(x, y - k / 2, r, INK if k < 2 else mix(mix(c, INK, 0.72), BRASS, 0.5 if 7 < k < 11 else 0.05))
    y -= 10 + jump
    g.oval(x, y, r, INK)
    g.oval(x, y, r - 1.5, BRASS)
    g.oval(x - 0.6, y - 0.8, r - 4, mix(BRASS, CREAM, 0.5))
    g.oval(x, y, r - 5.5, mix(c, INK, 0.45))
    g.oval(x, y, r - 7.5, mix(c, (255, 226, 150), 0.65 * glow))
    g.layer(lambda m: m.oval(x - 5, y - 8, r * 0.42, 255, r * 0.24), (255, 246, 220), 0.34, 2.5)
    g.text(x, y, name, (15.5 if r > 22 else 12) if len(name) < 5 else 9, INK if glow > 0.5 else CREAM, style="Black")


def arch(g, x, y, w, h, c):
    g.layer(lambda m: m.oval(x, y - h * 0.4, w * 0.8, 255), c, 0.22, 9, True)
    for grow, col in ((6.5, INK), (5, mix(c, INK, 0.25)), (3.5, c), (0, (8, 4, 6))):
        k = grow
        (a, b), (e, f) = g.p([(x - w / 2 - k, y - h - k), (x + w / 2 + k, y + h + k)])
        g.d.pieslice([a, b, e, f], 180, 360, fill=col)
    g.line([(x - w / 2 - 5, y + 1), (x + w / 2 + 5, y + 1)], mix(c, INK, 0.6), 2)


def lamp(g, x, y, r, c, on, name):
    if on:
        g.layer(lambda m: m.oval(x, y, r + 5, 255), c, 0.6, 6, True)
    g.oval(x, y, r, mix(c, (255, 240, 200), 0.35) if on else mix(c, INK, 0.62), edge=BRASS, w=1.4)
    g.text(x, y - 0.5, name, r * 1.35, INK if on else mix(c, CREAM, 0.35), style="Black")


def ball(g, x, y, r=10):
    g.layer(lambda m: m.oval(x + 4, y + 7, r, 255), INK, 0.6, 3)
    for k in range(10):
        g.oval(x - k * 0.32, y - k * 0.42, r * (1 - k * 0.095), mix((86, 78, 76), (255, 250, 240), k / 9))


def turntable(g):
    cx, cy, r = T.RECORD[0], T.RECORD[1], T.RECORD[2] - 5
    g.layer(lambda m: m.oval(cx + 6, cy + 12, r + 5, 255), INK, 0.75, 9)
    g.oval(cx, cy, r + 5, INK)
    g.oval(cx, cy, r + 4, (150, 144, 138))
    g.oval(cx, cy, r + 0.5, CHROME)
    for a in range(0, 360, 5):
        q = math.radians(a)
        g.oval(cx + (r + 2) * math.cos(q), cy + (r + 2) * math.sin(q), 1.3, INK)
    g.oval(cx, cy, r - 2.5, (16, 12, 13))
    for k in range(62, r - 6, 3):
        g.oval(cx, cy, k, None, edge=mix((16, 12, 13), (70, 58, 54), 0.55 if k % 27 == 8 else 0.28), w=0.5)

    def shine(m):
        for a, s in ((30, 9), (210, 9), (118, 4), (298, 4)):
            m.poly([(cx, cy)] + [(cx + (r - 4) * math.cos(math.radians(a + b)), cy + (r - 4) * math.sin(math.radians(a + b))) for b in (-s, -s / 2, 0, s / 2, s)], 255)
    g.layer(shine, (255, 200, 130), 0.20, 5)
    arm = curve([(296, 26), (272, 64), (232, 114), (200, 146)])
    g.layer(lambda m: m.line([(x + 8, y + 13) for x, y in arm], 255, 8), INK, 0.7, 4)
    g.oval(296, 26, 25, INK)
    g.oval(296, 26, 23.5, (120, 114, 110))
    g.oval(296, 26, 18, CHROME)
    g.rail([(306, 9), (296, 26)], (110, 100, 96), 15)
    g.rail(arm, CHROME, 7)
    g.oval(296, 26, 8, BRASS, edge=INK)
    head = [(206, 131), (219, 144), (194, 171), (179, 158)]
    g.poly(head, INK)
    g.poly([(206, 134), (216, 144), (194, 167), (182, 158)], (58, 46, 44))
    g.poly([(192, 149), (203, 159), (194, 167), (182, 158)], ORANGE)


def label(g, turned):
    """The label is the only thing one sees turning on a record; turned in degrees"""
    cx, cy, n = T.RECORD[0], T.RECORD[1], 64
    k = Pen(Image.new("RGB", (2 * n * Z, 2 * n * Z), INK), n, n)
    for q, c in ((58, INK), (56, ORANGE), (50, GOLD), (44, RUST), (38, CREAM)):
        k.oval(0, 0, q, c)
    k.text(0, -15, "BEAT", 25, WINE, style="Black")
    k.text(0, 16, "MACHINE", 16.5, WINE, style="Black")
    k.oval(0, 0, 3.4, CHROME, edge=INK)
    m = Pen(Image.new("L", k.img.size, 0), n, n)
    m.oval(0, 0, 58, 255)
    (x, y), = g.p([(cx - n, cy - n)])
    g.img.paste(k.img.rotate(-turned, Image.BICUBIC), (round(x), round(y)), m.img)


XL, XR, YB, YF, HI = 780, 1130, 205, 410, 182        # the tape machine: left, right, back, front, height
REELS = ((874, 58, 20), (1044, 40, 55))                # x, radius of the wound tape, angle at the start
REEL_Y, REEL_R = 293, 74


def P(x, y, h=0.0):
    px, py, s = tilt(x, y)
    return px, py - h * s


def quad(a, b, c, d):
    return [P(*q) for q in (a, b, c, d)]


def disc(x, y, r, h, a=0, b=360, step=5):
    return [P(x + r * math.cos(math.radians(q)), y + r * math.sin(math.radians(q)), h) for q in range(a, b + 1, step)]


def reel(g, n, turned):
    """A reel lying on the machine; only its metal disc turns"""
    (cx, full, turn), y0, r = REELS[n], REEL_Y, REEL_R
    turn += turned
    g.layer(lambda m: m.poly(disc(cx - 5, y0 + 9, r + 2, HI), 255), INK, 0.8, 5)
    for k in range(5):
        g.poly(disc(cx, y0, r, HI + k), mix(CHROME, INK, 0.55))
    g.poly(disc(cx, y0, r - 1, HI + 5), (130, 122, 114))
    for k in range(12):                                             # the wound tape has thickness
        g.poly(disc(cx, y0, full, HI + 5 + k), mix((104, 58, 38), INK, 0.35 + 0.2 * (k % 2)))
    g.poly(disc(cx, y0, full, HI + 17), (112, 62, 42))
    for q in range(26, full, 5):
        c = disc(cx, y0, q, HI + 17)
        g.line(c, mix((112, 62, 42), INK, 0.25), 0.6)
    # upper flange: a metal disc with three openings, through which the tape shows
    m = Pen(Image.new("L", g.img.size, 0), g.x, g.y)
    for k in range(7):
        m.poly(disc(cx, y0, r, HI + 17 + k * 0.5), 255)
    holes = Pen(Image.new("L", g.img.size, 0), g.x, g.y)
    for a in (0, 120, 240):
        q = math.radians(a + turn)
        holes.poly(disc(cx + r * 0.58 * math.cos(q), y0 + r * 0.58 * math.sin(q), r * 0.27, HI + 20), 255)
    m.img = ImageChops.subtract(m.img, holes.img)
    g.img.paste(Image.new("RGB", g.img.size, mix(CHROME, INK, 0.5)), (0, 0), m.img)
    m2 = Pen(Image.new("L", g.img.size, 0), g.x, g.y)
    m2.poly(disc(cx, y0, r - 0.8, HI + 20.5), 255)
    m2.img = ImageChops.subtract(m2.img, holes.img)
    face = Pen(Image.new("RGB", g.img.size, (206, 198, 186)), g.x, g.y)
    for a, wide, c in ((-52, 20, (250, 242, 226)), (128, 20, (244, 234, 216)), (30, 14, (166, 156, 146)), (210, 14, (166, 156, 146))):
        face.layer(lambda n: n.poly([P(cx, y0, HI + 20)] + disc(cx, y0, r + 2, HI + 20, a - wide, a + wide, 4), 255), c, 0.9, 5)
    g.img.paste(face.img, (0, 0), m2.img)
    g.d = ImageDraw.Draw(g.img)
    for a in (0, 120, 240):                                         # edges of the openings: light below, dark above
        q = math.radians(a + turn)
        hx, hy = cx + r * 0.58 * math.cos(q), y0 + r * 0.58 * math.sin(q)
        g.line(disc(hx, hy, r * 0.27, HI + 20, 180, 360), INK, 2)
        g.line(disc(hx, hy, r * 0.27, HI + 20, 10, 170), (255, 246, 228), 1.2)
    g.line(disc(cx, y0, r - 1, HI + 20.5), (255, 246, 230), 1.1)
    for k in range(16):                                             # hub
        g.poly(disc(cx, y0, 13, HI + 20 + k * 0.6), INK if k < 2 else mix(BRASS, INK, 0.45))
    g.poly(disc(cx, y0, 13, HI + 30), BRASS)
    g.poly(disc(cx, y0, 8, HI + 30), mix(BRASS, CREAM, 0.5))
    for a in (0, 120, 240):
        q = math.radians(a + turn)
        g.line([P(cx, y0, HI + 30), P(cx + 11 * math.cos(q), y0 + 11 * math.sin(q), HI + 30)], INK, 2)


FRONT = (P(XL, YF)[0] + 15, P(XL, YF, HI)[1] + 11)       # corner of the display on the table
NAMES = ("KICK", "HAT", "CLAP", "BASS", "CHORDS", "LEAD")
DISPLAY = (int(X0 + FRONT[0]), int(Y0 + FRONT[1]), 1009 - int(X0 + FRONT[0]), 42)           # rectangles on the page
ROW = lambda i: (int(X0 + FRONT[0]), round(Y0 + FRONT[1] + 44 + i * 18.4), 77, 17)
METER = lambda i: (int(X0 + FRONT[0]) + 77, round(Y0 + FRONT[1] + 44 + i * 18.4), 1009 - int(X0 + FRONT[0]) - 77, 17)


def display(g, one, two):
    x0, y0 = FRONT
    g.box(x0, y0, 250, 41, (24, 10, 6), INK, 4, 1.5)
    mid, y1, y2 = (x0 + 1000) / 2, y0 + 12, y0 + 30.5
    s1, s2 = min(21, 330 / max(1, len(one))), min(16.5, 330 / max(1, len(two)))
    g.layer(lambda m: (m.text(mid, y1, one, s1, 255, style="Black"), m.text(mid, y2, two, s2, 255)), ORANGE, 0.9, 4, True)
    g.text(mid, y1, one, s1, AMBER, style="Black")
    g.text(mid, y2, two, s2, GOLD)
    g.layer(lambda m: m.poly([(x0 + 4, y0 + 2), (x0 + 90, y0 + 2), (x0 + 60, y0 + 39), (x0 + 4, y0 + 39)], 255), (255, 230, 200), 0.07, 1)


def track_name(g, i, state):
    """0 = locked, 1 = next, 2 = plays"""
    x0, y = FRONT[0], FRONT[1] + 44 + i * 18.4
    g.box(x0, y, 250, 16.8, (40, 30, 28), INK, 3)
    lit = (None, GOLD, (255, 74, 48))[state]
    if lit:
        g.layer(lambda m: m.oval(x0 + 9, y + 8.4, 6, 255), lit, 0.6, 4, True)
    g.oval(x0 + 9, y + 8.4, 4, lit or (74, 54, 48), edge=INK)
    g.text(x0 + 18, y + 8, NAMES[i], 14.5, CREAM if state else (150, 126, 106), "lm")


def track_meter(g, i, level):
    x0, y = FRONT[0], FRONT[1] + 44 + i * 18.4
    for k in range(13):
        c = (232, 70, 40) if k > 9 else (AMBER if k > 6 else (232, 196, 110))
        g.box(x0 + 78 + k * 11.8, y + 3, 9.6, 10.8, c if k < level else (62, 46, 42), r=1.5)


def tape_machine(g):
    """A reel-to-reel machine that stands beside the table, seen in the same perspective: walnut case with a visible side,
    reels lying on top, the front with display and meters faces the player (it stays a plain rectangle, good for film strips)"""
    def block(x, y, w, d, h0, h1, top, front):
        """A box on the machine: left side, front, top"""
        g.poly(quad((x, y, h0), (x, y, h1), (x, y + d, h1), (x, y + d, h0)), mix(front, INK, 0.45))
        g.poly(quad((x, y + d, h0), (x + w, y + d, h0), (x + w, y + d, h1), (x, y + d, h1)), front)
        g.poly(quad((x, y, h1), (x + w, y, h1), (x + w, y + d, h1), (x, y + d, h1)), top)

    def textured(img_pen, pts):
        m = Pen(Image.new("L", g.img.size, 0), g.x, g.y)
        m.poly(pts, 255)
        g.img.paste(img_pen.img, (0, 0), m.img)
        g.d = ImageDraw.Draw(g.img)

    # shadow on the wood: to the left and in front
    g.layer(lambda m: m.poly([P(XL - 26, YB + 20), P(XL - 26, YF + 14), P(XR, YF + 24), P(XR, YB)], 255), INK, 0.85, 9)
    for x in (XL + 26, XL + 210):                                       # rubber feet
        g.box(P(x, YF)[0] - 11, P(x, YF)[1] - 3, 22, 8, INK, r=2)
    left, top = P(XL, YF, 0), P(XL, YF, HI)
    # side of the case, in the shade, with a handle let into it
    w = Pen(Image.new("RGB", g.img.size, INK), g.x, g.y)
    wood(w, 700, 0, 90, 410, mix(WALNUT, INK, 0.42), 51, True)
    textured(w, quad((XL, YB, 0), (XL, YB, HI), (XL, YF, HI), (XL, YF, 0)))
    g.poly(quad((XL, 270, 96), (XL, 270, 122), (XL, 345, 122), (XL, 345, 96)), INK)
    g.poly(quad((XL, 274, 98), (XL, 274, 106), (XL, 341, 106), (XL, 341, 98)), BRASS)
    # top: walnut frame with a sunk plate of brushed metal
    w = Pen(Image.new("RGB", g.img.size, INK), g.x, g.y)
    wood(w, 700, 0, 310, 240, mix(WALNUT, (190, 120, 70), 0.15), 52, True)
    textured(w, quad((XL, YB, HI), (XR, YB, HI), (XR, YF, HI), (XL, YF, HI)))
    g.line([P(XL, YB, HI), P(XL, YF, HI), P(XR, YF, HI)], mix(WALNUT, CREAM, 0.45), 1.6)
    plate = quad((XL + 11, YB + 9, HI), (XR, YB + 9, HI), (XR, YF - 9, HI), (XL + 11, YF - 9, HI))
    w = Pen(Image.new("RGB", g.img.size, INK), g.x, g.y)
    rnd = random.Random(9)
    for k in range(0, 480):
        w.d.line(w.p([(700, k / 2), (1010, k / 2)]), fill=mix((150, 140, 128), (198, 188, 172), rnd.uniform(0, 0.8) * (0.55 + 0.45 * math.sin(k / 70))), width=Z)
    textured(w, plate)
    g.line(plate + plate[:1], INK, 1.6)
    g.layer(lambda m: m.line([plate[0], plate[1]], 255, 9), INK, 0.55, 3)
    g.layer(lambda m: m.line([plate[0], plate[3]], 255, 7), INK, 0.45, 3)
    # the tape runs from reel to reel past the heads
    for a, b in (((802, 312), (826, 380)), ((826, 380), (1046, 380)), ((1046, 380), (1100, 330))):
        g.line([P(*a, HI + 1), P(*b, HI + 1)], INK, 4.5)
        g.line([P(*a, HI + 5), P(*b, HI + 5)], (112, 62, 40), 3)
    for n in range(2):
        reel(g, n, 0)
    # head cover, rollers, keys
    for x, y in ((826, 380), (1046, 380)):
        for k in range(14):
            g.poly(disc(x, y, 5.5, HI + k), mix(CHROME, INK, 0.5 if k else 0.9))
        g.poly(disc(x, y, 5.5, HI + 14), CHROME)
    g.layer(lambda m: m.poly(quad((924, 366, HI), (1000, 366, HI), (1000, 402, HI), (924, 402, HI)), 255), INK, 0.7, 4)
    block(930, 368, 62, 26, HI, HI + 16, (104, 94, 86), (58, 50, 46))
    g.line([P(930, 394, HI + 16), P(992, 394, HI + 16)], CREAM, 1)
    for k in range(4):
        x = 842 + k * 20
        block(x, 374, 16, 22, HI, HI + 7, (190, 44, 34) if k == 0 else (232, 220, 196), (110, 24, 20) if k == 0 else (150, 136, 116))
    # front: display and meters
    (fx, base), ft = left, top[1]
    w = Pen(Image.new("RGB", g.img.size, INK), g.x, g.y)
    wood(w, 760, ft, 250, base - ft, WALNUT, 53)
    textured(w, [(fx, ft), (1010, ft), (1010, base), (fx, base)])
    g.line([(fx, ft + 0.5), (1010, ft + 0.5)], mix(WALNUT, CREAM, 0.6), 1.6)
    g.line([(fx, ft), (fx, base)], INK, 1.2)
    g.box(fx + 9, ft + 6, 250, base - ft - 11, INK, r=4)
    g.box(fx + 10, ft + 7, 250, base - ft - 13, (150, 140, 126), r=3)
    g.line([(fx + 12, base - 6.5), (1010, base - 6.5)], (226, 214, 194), 1.2)
    display(g, "", "")
    for i in range(6):
        track_name(g, i, 0)
        track_meter(g, i, 0)


def ashtray(g):
    """The plain round one of every bar: thick clear glass, seen from the side, four U-shaped notches in the rim; the wood shows through"""
    cx, top, high = 884, 434, 40
    WHITE = (255, 248, 234)

    def arc(r, ry, y, a, b, step=3):
        return [(cx + r * math.cos(math.radians(q)), y + ry * math.sin(math.radians(q))) for q in range(a, b + 1, step)]
    body = arc(86, 31, top, 180, 360) + arc(83, 30, top + high, 0, 180)
    inner = lambda m, v=255: m.oval(cx, top + 1, 73, v, 24)
    g.layer(lambda m: m.oval(cx + 8, top + high + 8, 92, 255, 32), INK, 0.8, 7)
    g.layer(lambda m: m.oval(cx + 26, top + high + 20, 60, 255, 13), (255, 206, 140), 0.55, 6, True)       # light gathered on the table
    g.layer(lambda m: m.poly(body, 255), (226, 222, 214), 0.26)
    g.layer(lambda m: (m.poly(body, 255), inner(m, 0)), (20, 16, 18), 0.22)
    # refraction in the thick wall and the bottom: bands that follow the round, light and dark in turn
    for dy, w, c, s, a, b in ((9, 5, WHITE, 0.30, 12, 168), (17, 4, INK, 0.45, 8, 172), (22, 3, WHITE, 0.62, 20, 160), (27, 5, INK, 0.40, 4, 176), (32, 3.4, WHITE, 0.70, 30, 172), (37, 3, INK, 0.42, 10, 170)):
        g.layer(lambda m: m.line(arc(84 - dy * 0.05, 30.5, top + dy, a, b), 255, w), c, s, 0.9)

    def columns(m):                             # upright reflections of the lamps
        for a, wide in ((22, 5), (38, 3), (72, 7), (112, 4), (148, 6), (163, 3)):
            x, y = cx + 84 * math.cos(math.radians(a)), top + 30 * math.sin(math.radians(a))
            m.line([(x, y + 6), (x * 0.985 + cx * 0.015, y + high - 5)], 255, wide)
    g.layer(columns, WHITE, 0.40, 1.6)
    # inside: far wall, bottom, ash
    g.layer(inner, (30, 22, 20), 0.42)
    g.layer(lambda m: m.poly(arc(72, 23, top + 1, 180, 360) + arc(66, 17, top + 14, 180, 360)[::-1], 255), WHITE, 0.30, 1.5)
    g.layer(lambda m: m.line(arc(66, 17, top + 14, 184, 356), 255, 1.6), WHITE, 0.6, 0.5)
    g.layer(lambda m: m.oval(cx, top + 9, 56, 255, 14), (196, 184, 168), 0.22, 2)
    rnd = random.Random(3)
    for _ in range(110):
        a, q = rnd.uniform(0, 6.28), rnd.uniform(0, 1) ** 0.6
        g.oval(cx - 14 + 32 * q * math.cos(a), top + 9 + 8 * q * math.sin(a), rnd.uniform(0.8, 2.3), rnd.choice(((150, 140, 132), (110, 102, 98), (190, 180, 170))))
    for (x, y), (u, v) in (((cx - 50, top + 9), (cx - 26, top + 4)), ((cx - 22, top + 16), (cx + 2, top + 13))):        # stubs
        g.line([(x, y), (u, v)], INK, 8)
        g.line([(x, y), (u, v)], (226, 150, 74), 6.4)
        g.line([(u, v), (u + 5, v - 1)], (236, 228, 214), 6.4)
    # the rim: a flat ring that shines
    g.layer(lambda m: (m.oval(cx, top, 86, 255, 31), inner(m, 0)), WHITE, 0.34)
    for r, ry, y, s, w in ((86, 31, top, 0.95, 1.7), (73, 24, top + 1, 0.85, 1.4)):
        g.layer(lambda m: m.line(arc(r, ry, y, 0, 360), 255, w), WHITE, s)
    g.layer(lambda m: m.line(arc(80, 28, top, 196, 250), 255, 4), WHITE, 0.9, 1)
    g.layer(lambda m: m.line(arc(80, 28, top, 96, 124), 255, 3.4), WHITE, 0.8, 1)
    g.layer(lambda m: m.line(arc(83, 30, top + high, 6, 174), 255, 2), WHITE, 0.75, 0.4)

    def notch(a, n, deep):
        """U through the rim: outer and inner lip, dark in between"""
        def lip(r, ry, y, d):
            pts = []
            for k in range(13):
                s = -1 + k / 6
                q = math.radians(a + n * s)
                pts.append((cx + r * math.cos(q), y + ry * math.sin(q) + d * (1 - s ** 4)))
            return pts
        out, ins = lip(86, 31, top, deep), lip(73, 24, top + 1, deep * 0.85)
        g.layer(lambda m: m.poly(out + ins[::-1], 255), (66, 46, 38), 0.80)
        g.layer(lambda m: m.poly(out[3:10] + ins[3:10][::-1], 255), WHITE, 0.30, 1)
        for q in (out, ins):
            g.poly(q + [(q[0][0], q[0][1])], (70, 48, 38))
            g.line(q, (255, 248, 234), 1.7)
        for q in (0, -1):
            g.line([out[q], ins[q]], (255, 248, 234), 1.6)
    for a, n, deep in ((228, 8, 7), (316, 8, 7), (136, 9, 11), (48, 9, 11)):
        notch(a, n, deep)
    # the cigarette lies in the notch at the front right
    a, b = (cx - 6, top + 9), (cx + 96, top + 45)
    way = lambda q: (a[0] + (b[0] - a[0]) * q, a[1] + (b[1] - a[1]) * q)
    g.layer(lambda m: m.line([(way(0.66)[0] - 4, way(0.66)[1] + 12), (b[0] - 5, b[1] + 14)], 255, 7), INK, 0.6, 3)
    g.line([a, b], INK, 9.4)
    g.line([a, b], (244, 236, 222), 7.6)
    g.layer(lambda m: m.line([(way(0.1)[0], way(0.1)[1] + 2.2), (b[0], b[1] + 2.2)], 255, 2.4), (150, 110, 84), 0.5, 0.8)
    g.line([way(0.72), b], (222, 148, 74), 7.6)
    g.line([a, way(0.08)], (128, 118, 112), 7.6)
    g.line([way(0.08), way(0.11)], (255, 96, 30), 7.6)
    g.layer(lambda m: m.oval(*way(0.09), 9, 255), (255, 110, 30), 0.8, 5, True)


def smoke(g, turn=0.0):
    """turn 0-1: it rises by one wave and is back at the beginning"""
    turn *= 2 * math.pi
    a = (878, 443)                              # the glowing end of the cigarette
    way = curve([(a[0], a[1] - 5), (a[0] - 12, a[1] - 55), (a[0] + 16, a[1] - 115), (a[0] - 20, a[1] - 185), (a[0] + 12, a[1] - 265), (a[0] - 36, a[1] - 365)])

    def wisp(m, shift, wide):
        for i in range(len(way) - 1):
            t = i / len(way)
            m.line([(x + shift * t * math.sin(t * 9 - turn), y) for x, y in way[i:i + 2]], int(200 * (1 - t) ** 1.2 * (0.72 + 0.28 * math.sin(t * 15 - 2 * turn))), wide * (0.4 + 2.6 * t))
    g.layer(lambda m: wisp(m, 26, 5), (232, 214, 190), 0.5, 4)
    g.layer(lambda m: wisp(m, -20, 2.4), (244, 230, 208), 0.6, 2)


DECK = [(376, 62), (580, 62), (610, 90), (610, 184), (540, 226), (400, 226), (346, 194), (346, 92)]


def table(g):
    """Everything on the table that never moves, flat"""
    g.box(0, 0, 760, 530, WINE)
    # broad bands as on the walls of the time, sunk into the velvet
    for k, c in enumerate((RUST, ORANGE, GOLD, OLIVE)):
        for way in (1, -1):
            pts = curve([(MID + way * (40 + k * 17), 530), (MID + way * (44 + k * 17), 420), (MID + way * (120 + k * 17), 330), (MID + way * (126 + k * 17), 200), (MID + way * (60 + k * 17), 40), (MID + way * (60 + k * 17), 0)])
            g.line(pts, mix(WINE, c, 0.34), 14)
    rnd = random.Random(8)
    for _ in range(5000):
        g.d.point(g.p([(rnd.uniform(0, 750), rnd.uniform(0, 522))]), fill=mix(WINE, rnd.choice((INK, CREAM)), 0.2))
    # the small room, one level lower
    g.poly([(18, 230), (200, 226), (200, 526), (18, 526)], (44, 46, 30))
    for y in range(240, 530, 26):               # wallpaper: circles in circles
        for x in range(30, 200, 26):
            for r, c in ((12, (70, 66, 34)), (8, (96, 78, 36)), (4, (62, 44, 26))):
                g.oval(x, y, r, c)
    g.layer(lambda m: (m.box(18, 230, 182, 26, 255), m.box(18, 230, 14, 292, 255)), INK, 0.7, 8)
    left, right = sides(curve([(262, 340), (200, 372), (120, 392), (44, 382)]), 13)
    g.layer(lambda m: m.poly(left + right[::-1], 255), INK, 0.42, 2)        # the tunnel below the floor
    wood(g, 0, 0, 340, 60, WALNUT, 2)
    wood(g, 0, 0, 18, 530, WALNUT, 3, True)
    g.poly([(0, 40), (300, 40), (262, 120), (232, 226), (18, 240), (0, 240)], WALNUT2)
    turntable(g)
    # glass tube along the record: up again
    left, right = T.TUBE_SIDES
    g.layer(lambda m: m.poly([(x + 6, y + 10) for x, y in left + right[::-1]], 255), INK, 0.6, 5)
    g.poly(left + right[::-1], (50, 26, 24))
    for k in range(6, len(T.TUBE_WAY) - 5, 11):
        (x, y), (u, v) = T.TUBE_WAY[k], T.TUBE_WAY[k + 2]
        n = math.hypot(u - x, v - y)
        ux, uy = (u - x) / n, (v - y) / n
        g.line([(x - uy * 6 - ux * 5, y + ux * 6 - uy * 5), (x + ux * 3, y + uy * 3), (x + uy * 6 - ux * 5, y - ux * 6 - uy * 5)], AMBER, 2.6)
    g.layer(lambda m: m.line(sides(T.TUBE_WAY, 5)[1], 255, 4), (255, 240, 214), 0.35, 2)
    for q in (left, right):
        g.rail(q, CHROME, 4)
    # ways to the shots
    for pts, c in (([(MID, 424), (420, 390), (360, 358)], GOLD), ([(MID, 424), (MID, 296)], GOLD), ([(MID, 424), (560, 390), (620, 354)], ORANGE), ([(MID, 424), (600, 340), (684, 250)], RUST)):
        g.layer(lambda m: m.line(curve(pts), 255, 2.4), c, 0.55, 0.6)
    # raised deck
    g.layer(lambda m: m.poly([(x + 10, y + 40) for x, y in DECK], 255), INK, 0.8, 9)
    g.poly([(610, 184), (540, 226), (400, 226), (346, 194), (346, 220), (400, 253), (540, 253), (610, 211)], WALNUT2)
    g.line([(346, 219), (400, 252), (540, 252), (610, 210)], INK, 1.5)
    g.poly([(430, 226), (510, 226), (510, 252), (430, 252)], mix(WALNUT2, INK, 0.45))      # the way out
    g.poly(DECK, (126, 58, 34))
    keep = g.img.copy()
    for k in range(9, 0, -1):                   # a sun in the floor of the deck
        g.oval(MID, 226, k * 21, mix(RUST, GOLD, k % 3 / 3 * 0.8) if k % 2 else (126, 58, 34))
    mask = Pen(Image.new("L", g.img.size, 0), g.x, g.y)
    mask.poly(DECK, 150)
    g.img = Image.composite(g.img, keep, mask.img)
    g.d = ImageDraw.Draw(g.img)
    # walls
    g.lift = 7
    main = [T.OUTER[:-1] + [(738, 526)], [T.LANE_WALL[0], (704, 526)], [(236, 526), (236, 300)], [(18, 526), (18, 240)]]
    g.layer(lambda m: [m.line([(x + 5, y + 8) for x, y in q], 255, 8) for q in main], INK, 0.55, 4)
    for q in main:
        g.rail(q, CHROME, 8)
    g.rail(T.FLAP, CREAM, 5)
    for q in ([(392, 62), (374, 64), (346, 92), (346, 194), (400, 226), (428, 240)], [(548, 62), (580, 62), (610, 90), (610, 184), (540, 226), (512, 240)]):
        g.rail(q, BRASS, 6)
    for q in (T.SHELF_L, T.SHELF_R):
        g.rail(q, CREAM, 5)
    for q in T.LANE_POSTS:
        g.rail(q, CREAM, 4)
    g.rail(T.GATE, ORANGE, 3)
    g.rail(T.BACK, ORANGE, 6)
    g.oval(700, 335, 4.5, BRASS, edge=INK)
    x, y = T.LOCK
    arch(g, x, y + 4, 38, 24, GOLD)
    g.text(x, y + 15, "LOCK", 14, GOLD, style="Black")
    # tunnel into the small room; it ends above the slope: the ball rolls slowly to the flipper, the first shot is always easy
    arch(g, T.TUNNEL[0] + 2, T.TUNNEL[1] + 12, 36, 32, AMBER)
    g.rail(T.ROOF, CREAM, 6)
    arch(g, T.TUNNEL_OUT[0], T.TUNNEL_OUT[1], 32, 24, AMBER)
    for k, (x, y) in enumerate(curve([(46, 384), (52, 402), (76, 420), (100, 433)])[6::8]):
        g.oval(x, y, 1.8, AMBER)
    g.rail(T.SLOPE, CREAM, 6)
    g.rail(T.ROOM_FLOOR[:2], CREAM, 6)
    g.rail(T.ROOM_R, CHROME, 5)
    g.box(207, 497, 18, 12, (190, 44, 34), INK, 3)
    for f in (list, mirror):
        g.rail(f(T.GUIDE), CREAM, 6)
    # shadows of what stands on the table
    for x, y, r in T.BUMPERS:
        g.layer(lambda m: m.oval(x + 6, y + 10, r, 255), INK, 0.65, 6)
    for pts in T.RAMPS[:2]:
        left, right = sides(pts, 16)
        g.layer(lambda m: m.poly([(x + 10, y + 16) for x, y in left + right[::-1]], 255), INK, 0.6, 6)
    g.lift = 0


def leaned(flat, fx, fy, rect):
    """The piece rect (x, y, w, h on the table, leaned) of a flat picture whose corner lies at fx, fy"""
    x0, y0, w, h = (v * Z for v in rect)
    a = 1 - TILT                                                # size at the height Y of the picture: s = d0 + d1 Y
    d0, d1, t = 1 - a, a / (TH * Z), TILT
    n = d0 + d1 * y0
    half, high = TW * Z / 2, TH * Z
    ox, oy = fx * Z, fy * Z
    row = lambda cx, cy, c: (cx / n, cy / n, (cx * x0 + cy * y0 + c) / n)
    way = row(1, (half - ox) * d1, (half - ox) * d0 - half) + row(0, (high - oy) * d1 + t, (high - oy) * d0 - high * t) + (0, d1 / n)
    return flat.transform((round(w), round(h)), Image.PERSPECTIVE, way, Image.BICUBIC)


def lean(g):
    """Leans the finished table back, with the sides of the cabinet left and right"""
    box = tuple(round(v * Z) for v in (X0, Y0, X0 + TW, Y0 + TH))
    out = leaned(g.img, -X0, -Y0, (0, 0, TW, TH))
    side = Pen()
    wood(side, X0, Y0, TW, TH, WALNUT, 41, True)
    m = Pen(Image.new("L", g.img.size, 0), X0, Y0)
    e = TW * (1 - TILT) / 2
    m.poly([(e, 0), (TW - e, 0), (TW, TH), (0, TH)], 255)
    base = side.img.crop(box)
    base.paste(out, (0, 0), m.img.crop(box))
    g.img.paste(base, box[:2])
    g.d = ImageDraw.Draw(g.img)
    for k in (0, 1):
        f = (lambda x: x) if k == 0 else (lambda x: TW - x)
        g.layer(lambda m: m.poly([(f(e), 0), (f(e + 16), 0), (f(13), TH), (f(0), TH)], 255), INK, 0.55, 4)
        g.line([(f(e - 1), 0), (f(-1), TH)], INK, 5)
        g.line([(f(e - 2), 0), (f(-2), TH)], BRASS, 2.6)


def lamps():
    """Dim room: darkness with warm pools of light"""
    s = Image.new("RGB", (W // 4, H // 4), (112, 88, 80))
    for x, y, rx, ry, c in ((480, 200, 330, 230, (255, 206, 150)), (500, 420, 260, 130, (250, 176, 120)), (110, 90, 190, 170, (255, 214, 160)), (880, 120, 170, 170, (255, 214, 164)),
                            (890, 300, 180, 110, (255, 222, 180)), (886, 456, 140, 76, (255, 240, 214)), (110, 390, 130, 140, (255, 214, 140)), (1150, 270, 230, 330, (255, 236, 214)), (640, 585, 760, 70, (255, 236, 214))):
        m = Image.new("L", s.size, 0)
        ImageDraw.Draw(m).ellipse([(x - rx) / 4, (y - ry) / 4, (x + rx) / 4, (y + ry) / 4], fill=255)
        m = m.filter(ImageFilter.GaussianBlur(22))
        s = ImageChops.lighter(s, Image.composite(Image.new("RGB", s.size, c), s, m))
    return s.resize((W, H), Image.BICUBIC)


LIGHT = lamps()


def lit(img, rect):
    """From the large picture of a piece of the page to the finished one: lamp light, and a soft bloom around what shines"""
    x, y, w, h = rect
    img = ImageChops.multiply(img.resize((w, h), Image.LANCZOS), LIGHT.crop((x, y, x + w, y + h)))
    bright = img.point(lambda v: max(0, v - 150) * 2).filter(ImageFilter.GaussianBlur(7))
    return ImageChops.screen(img, bright.point(lambda v: int(v * 0.42)))


PAD = 18                                        # a piece is finished with this margin, so that its edges fit to the page


def floor(flat, draw, rect):
    """A piece rect of the page with something drawn on the flat table; draw(pen)"""
    x, y, w, h = rect[0] - X0 - PAD, rect[1] - Y0 - PAD, rect[2] + 2 * PAD, rect[3] + 2 * PAD
    x, y, right, below = max(0, x), max(0, y), min(TW, x + w), min(TH, y + h)
    w, h = right - x, below - y
    back = lambda px, py: (lambda v: (TW / 2 + (px - TW / 2) * (1 + v * (1 / TILT - 1)), TH * (1 - v)))((1 - py / TH) * TILT / (1 - (1 - py / TH) * (1 - TILT)))
    q = [back(*p) for p in ((x, y), (right, y), (x, below), (right, below))]
    fx, fy = int(min(p[0] for p in q)) - 8, int(min(p[1] for p in q)) - 8
    gx, gy = int(max(p[0] for p in q)) + 8, int(max(p[1] for p in q)) + 8
    piece = Pen(flat.crop([v * Z for v in (X0 + fx, Y0 + fy, X0 + gx, Y0 + gy)]), -fx, -fy)
    draw(piece)
    done = lit(leaned(piece.img, fx, fy, (x, y, w, h)), (x + X0, y + Y0, w, h))
    cx, cy = rect[0] - X0 - x, rect[1] - Y0 - y
    return done.crop((cx, cy, cx + rect[2], cy + rect[3])).convert("RGBA")


def beside(big, draw, rect):
    """The same for what stands beside the table; big = the large picture of the page"""
    x, y, w, h = rect[0] - PAD, rect[1] - PAD, rect[2] + 2 * PAD, rect[3] + 2 * PAD
    piece = Pen(big.crop([v * Z for v in (x, y, x + w, y + h)]), X0 - x, Y0 - y)
    draw(piece)
    return lit(piece.img, (x, y, w, h)).crop((PAD, PAD, PAD + rect[2], PAD + rect[3])).convert("RGBA")


def transparent(black, white, light=None):
    """Colour and transparency from the same drawing on black and on white"""
    out = Image.new("RGBA", black.size)
    pa, pb, po, pl = black.load(), white.load(), out.load(), light and light.load()
    for y in range(out.height):
        for x in range(out.width):
            p, q = pa[x, y], pb[x, y]
            alpha = max(0, min(255, 255 - min(q[i] - p[i] for i in range(3))))
            if alpha > 2:
                k = pl[x, y] if pl else (255, 255, 255)
                po[x, y] = tuple(min(255, p[i] * k[i] // alpha) for i in range(3)) + (alpha,)
    return out


def above(draw, rect, bright=0.0):
    """A transparent picture that lies over the balls; rect on the page; bright: how much the lamp light is forgotten"""
    x, y, w, h = rect[0] - X0, rect[1] - Y0, rect[2], rect[3]
    fx, fy, gx, gy = x - 90, y - 60, x + w + 90, min(TH, y + h) + 80
    pics = []
    for c in ((0, 0, 0), (255, 255, 255)):
        piece = Pen(Image.new("RGB", (round((gx - fx) * Z), round((gy - fy) * Z)), c), -fx, -fy)
        draw(piece)
        pics.append(leaned(piece.img, fx, fy, (x, y, w, h)).resize((w, h), Image.LANCZOS))
    light = LIGHT.crop((rect[0], rect[1], rect[0] + w, rect[1] + h))
    return transparent(*pics, Image.blend(light, Image.new("RGB", light.size, (255, 255, 255)), bright))


def sprite(w, h, draw):
    """A small transparent picture, not leaned, not dimmed"""
    pics = []
    for c in ((0, 0, 0), (255, 255, 255)):
        piece = Pen(Image.new("RGB", (w * Z, h * Z), c))
        draw(piece)
        pics.append(piece.img.resize((w, h), Image.LANCZOS))
    return transparent(*pics)


def slot(g, x, y, w, h):
    g.box(x, y, w, h, (58, 34, 26), BRASS, 11, 1.4)


def still(rest):
    """The flat table without what moves; the same with its lamps and letters at rest, drawn by rest(pen); the large picture of the whole page"""
    g = Pen()
    wood(g, 0, 0, W, H, WALNUT2, 11)
    g.x, g.y = X0, Y0
    table(g)
    bare = g.img.copy()
    rest(g)
    flat = g.img.copy()
    lean(g)
    wood(g, -X0, -Y0, X0, H, WALNUT2, 12, True)     # what the flat table left over at the edge
    # the wood beside the table goes on in one piece up to its leaning edge
    w, m = Pen(Image.new("RGB", g.img.size, INK), X0, Y0), Pen(Image.new("L", g.img.size, 0), X0, Y0)
    wood(w, 680, 0, 330, 524, mix(WALNUT2, INK, 0.12), 21)
    m.poly([(TW * (1 + TILT) / 2 + 5, 0), (1004, 0), (1004, 524), (TW + 5, 524)], 255)
    g.img.paste(w.img, (0, 0), m.img)
    g.d = ImageDraw.Draw(g.img)
    tape_machine(g)
    ashtray(g)
    g.x = g.y = 0
    wood(g, 1010, 0, 270, H, WALNUT2, 31)
    wood(g, 0, 532, W, 96, WALNUT2, 32)
    g.box(6, 4, 1008, 528, None, BRASS, 8, 4)
    return bare, flat, g
