"""DRAFT of the page STEP STACK (falling drum pads, src/stack_game.h) in two looks.
python stack_draft.py STATE.txt OUTFOLDER      STATE.txt = the pile written by test/stackdemo.cpp, 14 lines of 16 numbers, bottom row first
"""
import os
import random
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

FONTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "tools", "fonts")
Z, W, H = 2, 1280, 628
COLS, ROWS, C = 16, 14, 36
FX, FY = 262, 12
SOUNDS = ["KICK", "CLAP", "HAT", "CONGA", "BASS", "KEYS"]
LOOKS = {
    "A Drum Machine": dict(page=(196, 190, 176), panel=(214, 209, 196), edge=(120, 114, 102), field=(38, 40, 44), line=(52, 55, 60), ink=(48, 46, 44), text=(48, 46, 44), dim=(112, 106, 96),
                           value=(28, 44, 40), lcd=(158, 190, 160), accent=(214, 62, 40),
                           pads=[(224, 66, 48), (240, 140, 40), (236, 206, 70), (96, 176, 90), (64, 132, 206), (150, 98, 190), (255, 206, 90)], glow=0.45, round=7),
    "B Club bei Nacht": dict(page=(16, 10, 36), panel=(30, 20, 62), edge=(110, 70, 200), field=(10, 8, 26), line=(34, 26, 70), ink=(8, 6, 20), text=(236, 230, 255), dim=(164, 148, 222),
                             value=(120, 240, 255), lcd=(20, 14, 46), accent=(255, 60, 150),
                             pads=[(255, 50, 90), (255, 140, 40), (250, 230, 70), (60, 230, 130), (50, 160, 255), (190, 90, 255), (255, 220, 120)], glow=1.0, round=5),
}


def mix(a, b, t):
    return tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def font(size, style="Bold"):
    return ImageFont.truetype(os.path.join(FONTS, "TitilliumWeb-%s.ttf" % style), round(size * Z))


class Page:
    def __init__(self, look):
        self.k = look
        self.img = Image.new("RGB", (W * Z, H * Z), look["page"])
        self.light = Image.new("RGB", self.img.size, (0, 0, 0))
        self.d, self.l = ImageDraw.Draw(self.img), ImageDraw.Draw(self.light)

    def box(self, x, y, w, h, c, edge=None, r=8, width=2, d=None):
        (d or self.d).rounded_rectangle([x * Z, y * Z, (x + w) * Z - 1, (y + h) * Z - 1], r * Z, fill=c, outline=edge, width=width * Z)

    def text(self, x, y, s, size, c, anchor="mm", style="Bold"):
        self.d.text((x * Z, y * Z), s, font=font(size, style), fill=c, anchor=anchor)

    def pad(self, x, y, s, kind, lit=False, struck=False):
        """A rubber pad lit from inside; lit = lies on top and will be heard"""
        k, c = self.k, self.k["pads"][kind - 1]
        body = mix(c, (255, 255, 255), 0.55) if struck else (c if lit else mix(c, k["field"], 0.42))
        self.box(x + 1, y + 1, s - 2, s - 2, mix(body, (0, 0, 0), 0.55), r=k["round"])
        self.box(x + 1.5, y + 1.5, s - 3, s - 5.5, body, r=k["round"])
        self.box(x + 5, y + 4, s - 10, s * 0.3, mix(body, (255, 255, 255), 0.28), r=k["round"] - 3)
        if kind == 7:
            self.text(x + s / 2, y + s / 2, "G", s * 0.6, (110, 60, 10), style="Black")
        if lit or struck or kind == 7:
            self.box(x - 2, y - 2, s + 4, s + 4, mix((0, 0, 0), c, k["glow"] * (1 if struck or kind == 7 else 0.55)), r=9, d=self.l)

    def done(self):
        soft = self.light.filter(ImageFilter.GaussianBlur(9 * Z))
        return ImageChops.screen(self.img, soft).resize((W, H), Image.LANCZOS)


def draw(name, state):
    look = LOOKS[name]
    p, k, night = Page(look), look, name.startswith("B")
    rnd = random.Random(3)
    if night:
        for i in range(34):                     # beams of light behind everything
            x = rnd.uniform(-100, W)
            c = mix(k["page"], rnd.choice(k["pads"]), 0.13)
            p.d.polygon([(x * Z, 0), ((x + 14) * Z, 0), ((x + 190) * Z, H * Z), ((x + 110) * Z, H * Z)], fill=c)
    else:
        for _ in range(26000):                  # fine grain of a plastic case
            x, y = rnd.randrange(W * Z), rnd.randrange(H * Z)
            p.d.point((x, y), fill=mix(k["page"], rnd.choice(((0, 0, 0), (255, 255, 255))), 0.10))
    # --- field
    fw, fh = COLS * C, ROWS * C
    p.box(FX - 8, FY - 6, fw + 16, fh + 30, mix(k["field"], (0, 0, 0), 0.35), k["edge"], 10)
    p.box(FX, FY, fw, fh, k["field"], r=3)
    for c in range(COLS):
        for r in range(ROWS):
            p.box(FX + c * C + 1.5, FY + r * C + 1.5, C - 3, C - 3, mix(k["field"], k["line"], 0.75 if c // 4 % 2 == 0 else 0.35), r=5)
    now, piece, cells, gold = 6, 5, [(0, 0), (1, 0), (2, 0), (2, 1)], None
    px, py = 9, 10
    for x in sorted({a for a, _ in cells}):     # light of the falling piece shows where it will land
        top = max([r for r in range(ROWS) if state[r][px + x]], default=-1)
        low = min(b for a, b in cells if a == x)
        y0, y1 = FY + (ROWS - py - low) * C, FY + (ROWS - 1 - top) * C
        p.box(FX + (px + x) * C + 4, y0, C - 8, y1 - y0, mix(k["field"], k["pads"][piece - 1], 0.24), r=2)
    # light that runs over the steps
    p.box(FX + now * C, FY, C, fh, mix(k["field"], (255, 255, 255), 0.20), r=2)
    for c in range(COLS):
        top = max([r for r in range(ROWS) if state[r][c]], default=-1)
        for r in range(ROWS):
            if state[r][c]:
                p.pad(FX + c * C, FY + (ROWS - 1 - r) * C, C, state[r][c], r == top, r == top and c == now)
    for x, y in cells:
        p.pad(FX + (px + x) * C, FY + (ROWS - 1 - py - y) * C, C, piece, True)
    for c in range(COLS):                       # step lights
        on = c == now
        p.box(FX + c * C + 5, FY + fh + 6, C - 10, 10, k["accent"] if on else mix(k["accent"], (0, 0, 0), 0.62 if c % 4 == 0 else 0.8), r=3)
        if on:
            p.box(FX + c * C + 2, FY + fh + 3, C - 4, 16, k["accent"], r=4, d=p.l)
    # --- left: name, next, level, rows
    p.box(10, 8, 236, 78, k["panel"], k["edge"])
    p.text(128, 34, "STEP", 34, k["accent"], style="Black")
    p.text(128, 64, "STACK", 34, k["text"], style="Black")
    p.box(10, 94, 236, 148, k["panel"], k["edge"])
    p.text(128, 110, "NEXT", 20, k["dim"], style="SemiBold")
    p.box(38, 126, 180, 106, k["field"], r=8)
    for i, (x, y) in enumerate([(0, 0), (1, 0), (2, 0), (0, 1), (1, 1)]):
        p.pad(74 + x * C, 180 - y * C, C, 7 if i == 4 else 1, True)
    for i, (t, v) in enumerate((("LEVEL", "3"), ("ROWS", "19"))):
        p.box(10 + i * 120, 250, 116, 84, k["lcd"], k["edge"])
        p.text(68 + i * 120, 268, t, 18, mix(k["value"], k["lcd"], 0.25), style="SemiBold")
        p.text(68 + i * 120, 305, v, 42, k["value"], style="Black")
    p.box(10, 342, 236, 192, k["panel"], k["edge"])
    p.text(128, 357, "THE TOP PADS PLAY", 17, k["dim"], style="SemiBold")
    for i, s in enumerate(SOUNDS):
        x, y = 22 + i % 2 * 112, 374 + i // 2 * 52
        p.pad(x, y, 40, i + 1, True)
        p.text(x + 46, y + 19, s, 18, k["text"], "lm", "SemiBold")
    # --- right: pads and knobs
    x0, w = 856, 414
    p.box(x0, 8, w, 196, k["panel"], k["edge"])
    p.text(x0 + w / 2, 25, "PADS", 20, k["dim"], style="SemiBold")
    for n in range(8):
        x, y = x0 + 20 + n % 4 * 96, 126 - n // 4 * 80 + 0
        word, c = {0: ("TURN", 5), 1: ("DROP", 1), 2: ("TURN", 5)}.get(n, ("", 0))
        p.box(x, y, 86, 70, k["pads"][c - 1] if c else mix(k["field"], k["panel"], 0.35), k["ink"], 8)
        if c:
            p.text(x + 43, y + 24, word, 22, (255, 255, 255), style="Black")
            if n == 1:
                p.d.polygon([((x + a) * Z, (y + b) * Z) for a, b in ((31, 42), (55, 42), (43, 58))], fill=(255, 255, 255))
            else:
                way = 1 if n == 2 else -1
                p.d.arc([(x + 32) * Z, (y + 38) * Z, (x + 54) * Z, (y + 60) * Z], 150, 390, fill=(255, 255, 255), width=4 * Z)
                a = x + 43 + way * 10
                p.d.polygon([((a - 8) * Z, (y + 50) * Z), ((a + 8) * Z, (y + 50) * Z), (a * Z, (y + 60) * Z)], fill=(255, 255, 255))
    knobs = [("VOLUME", "-12 DB", .7), ("BEAT", "-10", .7), ("STYLE", "BOOM BAP", 0), ("START LEVEL", "1", 0), ("GOLD PADS", "ON", 1), ("MOVE", "Q-LINK", .55)]
    for i, (t, v, a) in enumerate(knobs):
        x, y, own = x0 + i % 2 * 210, 212 + i // 2 * 108, i == 5
        p.box(x, y, 204, 102, k["panel"], k["accent"] if own else k["edge"], width=3 if own else 2)
        cx, cy = x + 44, y + 51
        p.d.ellipse([(cx - 32) * Z, (cy - 32) * Z, (cx + 32) * Z, (cy + 32) * Z], fill=mix(k["field"], (0, 0, 0), 0.2))
        p.d.arc([(cx - 32) * Z, (cy - 32) * Z, (cx + 32) * Z, (cy + 32) * Z], 135, 135 + max(2, 270 * a), fill=k["accent"], width=6 * Z)
        p.d.ellipse([(cx - 20) * Z, (cy - 20) * Z, (cx + 20) * Z, (cy + 20) * Z], fill=mix(k["field"], (255, 255, 255), 0.25))
        p.text(x + 86, y + 34, t, 18, k["dim"], "lm", "SemiBold")
        p.text(x + 86, y + 64, v, 23, k["text"], "lm", "SemiBold")
    # --- bottom
    p.box(10, 544, 90, 76, k["accent"], k["ink"], 10)
    p.text(55, 581, "MENU", 24, (255, 255, 255), style="Black")
    p.box(108, 544, 138, 76, k["pads"][3], k["ink"], 10)
    p.text(177, 581, "PAUSE", 32, k["ink"], style="Black")
    for x, w, t, v in ((254, 592, "SCORE", "12 460"), (856, 414, "BEST", "38 900")):
        p.box(x, 544, w, 76, k["lcd"], k["edge"], 10)
        p.text(x + 18, 582, t, 22, mix(k["value"], k["lcd"], 0.25), "lm", "SemiBold")
        p.text(x + w - 20, 581, v, 46, k["value"], "rm", "Black")
    return p.done()


if __name__ == "__main__":
    with open(sys.argv[1]) as f:
        pile = [[int(v) for v in line.split()] for line in f if line.strip()]
    for title in LOOKS:
        draw(title, pile).save(os.path.join(sys.argv[2], "Step Stack Entwurf %s.png" % title))
