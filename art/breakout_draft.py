#!/usr/bin/env python3
"""Drafts of the Break Beat Box page (blocks left, paddle right): python breakout_draft.py OUTDIR"""
import math
import os
import random
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = os.path.normpath(os.path.join(HERE, "..", "..", "..", "tools", "fonts"))
S = 3                                   # everything is drawn larger, then reduced
W, H = 1280, 628
FX, FY, FW, FH = 10, 8, 1000, 520
EDGE = 15                               # frame at the left, top and bottom of the field
BW, BH, COLS, ROWS, BX = 38, 49, 8, 10, 80

RAINBOW = [(255, 62, 78), (255, 138, 36), (255, 214, 40), (70, 214, 84), (30, 200, 230), (62, 118, 255), (168, 84, 255), (255, 92, 190)]
THEMES = {
    "A": dict(name="ARCADE", top=(10, 16, 64), bottom=(34, 8, 74), pattern="hex", line=(70, 110, 230), frame=(120, 170, 255),
              panel=(18, 22, 58), slot=(32, 38, 92), edge=(84, 108, 220), accent=(255, 214, 40)),
    "B": dict(name="SUNSET", top=(60, 12, 96), bottom=(255, 104, 92), pattern="sun", line=(255, 120, 220), frame=(255, 170, 90),
              panel=(50, 14, 78), slot=(82, 26, 112), edge=(255, 110, 190), accent=(90, 240, 255)),
}
EXTRAS = [("BIG", (255, 62, 78), "PADDLE BIGGER"), ("FAST", (255, 150, 30), "PADDLE FASTER"), ("GLUE", (70, 214, 84), "BALL STICKS"),
          ("x3", (30, 200, 230), "THREE BALLS"), ("SLOW", (96, 128, 255), "BALL SLOWER"), ("LIFE", (255, 92, 190), "ONE MORE LIFE")]


def font(size, style="Bold"):
    return ImageFont.truetype(os.path.join(FONTS, "TitilliumWeb-%s.ttf" % style), int(size * S))


def mix(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def sc(*v):
    return [int(x * S) for x in v]


def gradient(w, h, stops):
    img = Image.new("RGB", (1, h))
    for y in range(h):
        t = y / max(1, h - 1) * (len(stops) - 1)
        i = min(int(t), len(stops) - 2)
        img.putpixel((0, y), mix(stops[i], stops[i + 1], t - i))
    return img.resize((w, h))


def glow(img, box, colour, blur, strength=1.0, shape="ellipse"):
    layer = Image.new("RGB", img.size, (0, 0, 0))
    getattr(ImageDraw.Draw(layer), shape)(sc(*box), fill=mix((0, 0, 0), colour, strength))
    img.paste(ImageChops.screen(img, layer.filter(ImageFilter.GaussianBlur(blur * S))))


def pill(img, x, y, w, h, colour, r=None, gloss=True):
    """A shiny rounded body: dark rim, vertical shading, highlight."""
    r = r if r is not None else min(w, h) / 2
    m = Image.new("L", sc(w, h), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, int(w * S) - 1, int(h * S) - 1], int(r * S), fill=255)
    img.paste(Image.new("RGB", m.size, mix(colour, (0, 0, 0), 0.55)), sc(x, y), m)
    iw, ih = w - 3, h - 3
    m2 = Image.new("L", sc(iw, ih), 0)
    ImageDraw.Draw(m2).rounded_rectangle([0, 0, m2.width - 1, m2.height - 1], max(1, int((r - 1.5) * S)), fill=255)
    body = gradient(m2.width, m2.height, [mix(colour, (255, 255, 255), 0.35), colour, mix(colour, (0, 0, 0), 0.28)])
    if gloss:
        g = Image.new("L", m2.size, 0)
        ImageDraw.Draw(g).rounded_rectangle([int(3 * S), int(2 * S), m2.width - int(3 * S), int(ih * 0.36 * S)], int(max(1, r * 0.6) * S), fill=110)
        body.paste(Image.new("RGB", body.size, (255, 255, 255)), (0, 0), g)
    img.paste(body, sc(x + 1.5, y + 1.5), m2)


def text(d, x, y, s, size, fill, anchor="mm", style="Bold"):
    d.text((int(x * S), int(y * S)), s, font=font(size, style), fill=fill, anchor=anchor)


def background(t):
    f = gradient(FW * S, FH * S, [t["top"], t["bottom"]] if t["pattern"] == "hex" else [(34, 10, 84), (126, 22, 128), (232, 62, 122), (255, 150, 84)])
    d = ImageDraw.Draw(f)
    if t["pattern"] == "hex":
        r = 30
        for j in range(-1, 14):
            for i in range(-1, 24):
                cx, cy = i * r * 1.5, j * r * math.sqrt(3) + (i % 2) * r * math.sqrt(3) / 2
                p = [(int((cx + (r - 2) * math.cos(a * math.pi / 3)) * S), int((cy + (r - 2) * math.sin(a * math.pi / 3)) * S)) for a in range(6)]
                k = 0.10 + 0.10 * (0.5 + 0.5 * math.sin(i * 1.7 + j * 2.3))
                d.polygon(p, fill=mix(mix(t["top"], t["bottom"], cy / FH if 0 < cy < FH else 0), t["line"], k), outline=mix(t["top"], t["line"], 0.42))
    else:
        rnd = random.Random(4)
        for _ in range(70):
            x, y, s = rnd.randrange(FW), rnd.randrange(260), rnd.choice((1, 1, 2))
            d.ellipse(sc(x, y, x + s, y + s), fill=(255, 230, 255))
        cx, cy, r = 600, 330, 150
        sun = gradient(2 * r * S, 2 * r * S, [(255, 240, 110), (255, 150, 70), (255, 60, 140)])
        m = Image.new("L", sun.size, 0)
        md = ImageDraw.Draw(m)
        md.ellipse([0, 0, m.width - 1, m.height - 1], fill=205)
        for k in range(6):
            y = r + 18 + k * 24
            md.rectangle(sc(0, y, 2 * r, y + 4 + k * 2), fill=0)
        f.paste(sun, sc(cx - r, cy - r), m)
        floor = 400
        d.rectangle(sc(0, floor, FW, FH), fill=(44, 8, 78))
        for k in range(-24, 25):
            d.line(sc(cx + k * 34, floor, cx + k * 150, FH), fill=(235, 70, 200), width=S)
        for k in range(8):
            y = floor + 120 * (k / 7.0) ** 2
            d.line(sc(0, y, FW, y), fill=(235, 70, 200), width=S)
    return f


LEVEL = ["GRRRRRRG", "RRRRRRRR", "RR.SS.RR", "RRRRRRRR", "RRRGGRRR", "RRRGGRRR", "RRRRRRRR", "RR.SS.RR", "RRRRRRRR", "GRRRRRRG"]


def draft(key, out):
    t = THEMES[key]
    img = Image.new("RGB", (W * S, H * S), t["panel"])
    d = ImageDraw.Draw(img)
    img.paste(background(t), sc(FX, FY))
    # frame of the field: pipes at the top, bottom and left; the right side is open
    for x, y, w, h in ((FX, FY, FW, EDGE), (FX, FY + FH - EDGE, FW, EDGE), (FX, FY, EDGE, FH)):
        pill(img, x, y, w, h, t["frame"], 6)
    glow(img, (FX + FW - 5, FY + 20, FX + FW, FY + FH - 20), (255, 40, 60), 6, 0.9, "rectangle")

    # blocks
    top = FY + EDGE
    gone = {(6, 4), (7, 4), (7, 5), (6, 5), (5, 5), (7, 6), (7, 3), (6, 6)}
    for r in range(ROWS):
        for c in range(COLS):
            k = LEVEL[r][c]
            if k == "." or (c, r) in gone:
                continue
            col = {"G": (255, 196, 40), "S": (186, 200, 220)}.get(k, RAINBOW[c])
            x, y = FX + BX + c * BW, top + r * BH
            pill(img, x + 1, y + 1, BW - 2, BH - 2, col, 7)
            if k != "R":            # silver needs two hits, gold never breaks
                d.rounded_rectangle(sc(x + 9, y + 12, x + BW - 9, y + BH - 12), 3 * S, outline=mix(col, (255, 255, 255), 0.7), width=2 * S)

    # a bursting block, falling extras, the ball with its trail, the paddle
    bx, by = FX + BX + 5.5 * BW, top + 5.5 * BH
    rnd = random.Random(8)
    for _ in range(26):
        a, l = rnd.random() * 6.28, 10 + rnd.random() * 42
        x, y, s = bx + math.cos(a) * l, by + math.sin(a) * l, 2 + rnd.random() * 4
        d.rectangle(sc(x, y, x + s, y + s), fill=rnd.choice(RAINBOW))
    for (name, col, _), x, y in ((EXTRAS[0], 520, 150), (EXTRAS[2], 700, 405), (EXTRAS[3], 860, 250)):
        glow(img, (x - 34, y - 18, x + 34, y + 18), col, 9, 0.75)
        pill(img, x - 34, y - 17, 68, 34, col)
        text(d, x, y - 1, name, 20, (255, 255, 255), style="Black")
    for k in range(9):
        x, y, s = 480 + k * 13, 330 - k * 6.4, 3 + k * 0.75
        d.ellipse(sc(x - s, y - s, x + s, y + s), fill=mix(t["bottom"], (255, 255, 255), 0.15 + k * 0.07))
    x, y = 600, 271
    glow(img, (x - 15, y - 15, x + 15, y + 15), (255, 255, 255), 8, 0.9)
    pill(img, x - 11, y - 11, 22, 22, (235, 242, 255), gloss=False)
    px, py, pw, ph = FX + FW - 58, 218, 26, 116
    glow(img, (px - 3, py - 3, px + pw + 3, py + ph + 3), t["accent"], 10, 0.8, "rectangle")
    pill(img, px, py, pw, ph, (255, 70, 60), 12)
    pill(img, px, py + 24, pw, ph - 48, (205, 216, 236), 3)
    pill(img, px + 7, py + 40, pw - 14, ph - 80, t["accent"], 5)

    # right: the Q-Link column, then the running extra
    def slot(x, y, w, h):
        d.rounded_rectangle(sc(x, y, x + w, y + h), 12 * S, fill=t["slot"], outline=t["edge"], width=2 * S)
    for i, (name, value, amount) in enumerate((("PADDLE", "50 %", 0.5), ("BALL", "NORMAL", 0.33), ("STRIP FEEL", "FINE", 0.0), ("VOLUME", "-12 DB", 0.7))):
        y = 8 + i * 110
        slot(1024, y, 246, 104)
        box = sc(1042, y + 20, 1106, y + 84)
        d.arc(box, 135, 405, fill=t["panel"], width=8 * S)
        if amount:
            d.arc(box, 135, 135 + 270 * amount, fill=RAINBOW[(i * 2 + 1) % 8], width=8 * S)
        text(d, 1122, y + 34, name, 21, mix(t["edge"], (255, 255, 255), 0.6), "lm", "SemiBold")
        text(d, 1122, y + 70, value, 25, (255, 255, 255), "lm", "SemiBold")
    slot(1024, 448, 246, 80)
    pill(img, 1036, 470, 68, 36, EXTRAS[2][1])
    text(d, 1070, 487, "GLUE", 20, (255, 255, 255), style="Black")
    d.rounded_rectangle(sc(1118, 480, 1256, 496), 8 * S, fill=t["panel"])
    d.rounded_rectangle(sc(1118, 480, 1206, 496), 8 * S, fill=EXTRAS[2][1])

    # bottom: start, score, best, level, lives
    pill(img, 10, 540, 190, 80, (70, 214, 84), 14)
    text(d, 105, 579, "PAUSE", 38, (8, 40, 20), style="Black")
    for x, w, name, value, col in ((212, 230, "SCORE", "012480", (255, 255, 255)), (454, 230, "BEST", "038900", t["accent"]), (696, 120, "LEVEL", "3", (255, 150, 60))):
        slot(x, 540, w, 80)
        text(d, x + w / 2, 556, name, 18, mix(t["edge"], (255, 255, 255), 0.6), style="SemiBold")
        text(d, x + w / 2, 592, value, 42, col, style="Black")
    slot(828, 540, 442, 80)
    text(d, 900, 580, "LIVES", 24, mix(t["edge"], (255, 255, 255), 0.6), style="SemiBold")
    for i in range(3):
        x = 964 + i * 62
        pill(img, x, 554, 16, 52, (255, 70, 60), 7)
        pill(img, x, 566, 16, 28, (205, 216, 236), 2)

    path = os.path.join(out, "Break Beat Box Entwurf %s.png" % key)
    img.resize((W, H), Image.LANCZOS).save(path)
    print(path)


if __name__ == "__main__":
    os.makedirs(sys.argv[1], exist_ok=True)
    for k in THEMES:
        draft(k, sys.argv[1])
