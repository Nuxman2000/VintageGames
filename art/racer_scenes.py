"""The three landscapes of COAST RUN and the banners, in coarse pixels like the games of 1986.

Everything is drawn small and enlarged without smoothing: one pixel of the drawing is 4 pixels on the screen.
"""
import math
import random

from PIL import Image, ImageDraw

from breakout_draft import FW, S, font, mix
from racer_draft import HALF, HORIZON, ROAD_H, backdrop, centre, palm

PIXEL = 4
RW, RH = FW // PIXEL, ROAD_H // PIXEL    # a road picture as drawn


def pixel(img, n):
    """Coarse pixels of n x n, few colours, hard edges; a half transparent shadow stays one."""
    w, h = max(1, -(-img.width // n)), max(1, -(-img.height // n))
    img = img.convert("RGBA").resize((w, h), Image.BOX)
    px = img.load()
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            a = 255 if a > 170 else 110 if a > 55 else 0
            px[x, y] = tuple(min(255, (c + 12) // 24 * 24) for c in (r, g, b)) + (a,) if a else (0, 0, 0, 0)
    return img.resize((w * n, h * n), Image.NEAREST)


def leafy(d, x, y, s, q):
    p = lambda a, b: (int((x + a * s) * q), int((y + b * s) * q))
    d.rectangle([p(-11, -120), p(11, 0)], fill=(112, 74, 44))
    for a, b, r, c in ((-52, -150, 56, (28, 112, 48)), (50, -146, 58, (28, 112, 48)), (0, -205, 70, (44, 150, 62)),
                       (-22, -222, 36, (96, 196, 84)), (28, -168, 26, (96, 196, 84))):
        d.ellipse([p(a - r, b - r), p(a + r, b + r)], fill=c)


def fir(d, x, y, s, q):
    p = lambda a, b: (int((x + a * s) * q), int((y + b * s) * q))
    d.rectangle([p(-10, -40), p(10, 0)], fill=(72, 48, 48))
    for foot, half, top in ((-30, 92, -150), (-95, 74, -210), (-160, 54, -272)):
        d.polygon([p(-half, foot), p(half, foot), p(0, top)], fill=(20, 84, 92))
        d.polygon([p(-half * 0.5, (foot + top) / 2), p(half * 0.5, (foot + top) / 2), p(0, top)], fill=(224, 240, 255))


SCENES = [
    {"ground": ((244, 200, 120), (230, 180, 100)), "kerb": ((236, 60, 66), (250, 246, 240)), "road": ((104, 104, 120), (94, 94, 110)),
     "haze": (255, 176, 140), "tree": palm, "hills": ((120, 62, 140), None)},
    {"ground": ((104, 196, 76), (84, 176, 64)), "kerb": ((250, 206, 40), (40, 60, 120)), "road": ((118, 114, 112), (106, 102, 100)),
     "haze": (170, 220, 240), "tree": leafy, "hills": ((52, 136, 88), None)},
    {"ground": ((214, 228, 250), (186, 204, 238)), "kerb": ((70, 130, 250), (250, 250, 255)), "road": ((70, 74, 104), (60, 64, 94)),
     "haze": (90, 90, 170), "tree": fir, "hills": ((62, 70, 134), (226, 236, 255))},
]


def road(scene, bend, step, steps):
    """One picture of the road at half size, made of pixels of 2 x 2"""
    s, q = SCENES[scene], 1 / PIXEL
    img = Image.new("RGB", (RW, RH))
    d = ImageDraw.Draw(img)
    for y in range(RH):
        t = (y + 0.5) / RH
        k = (1.15 / (t + 0.035) + step / steps * 2) % 2 < 1
        far = max(0.0, 1 - t * 5) * 0.6
        c, hw = centre(t, bend) * q, (HALF * t + 9) * q
        for half, name in ((None, "ground"), (hw * 1.13, "kerb"), (hw, "road")):
            line = [0, y, RW, y] if half is None else [round(c - half), y, round(c + half), y]
            d.line(line, fill=mix(s[name][0 if k else 1], s["haze"], far))
        if k and t > 0.05:
            for lane in (-1 / 3, 1 / 3):
                m, w = c + lane * hw, hw * 0.016
                d.line([round(m - w), y, round(m + w), y], fill=mix((250, 246, 240), s["haze"], far))
    for n in range(14):                     # the furthest first: near trees cover far ones
        t = 1 / (1.05 + (14 - n - step / steps) * 2 / 1.15) - 0.035
        if 0.03 < t < 1.25:
            for side in (-1, 1):
                s["tree"](d, centre(min(t, 1), bend) + side * (HALF * t + 9) * 1.42, t * ROAD_H, t * 0.95, q)
    return img.resize((RW * 2, RH * 2), Image.NEAREST).convert("RGBA")


def sky(scene):
    if scene == 0:
        img = backdrop(False)
    else:
        img = Image.new("RGB", (FW, HORIZON))
        d = ImageDraw.Draw(img)
        a, b = (((40, 120, 220), (190, 232, 250)), ((10, 10, 48), (74, 60, 150)))[scene - 1]
        for y in range(HORIZON):
            d.line([0, y, FW, y], fill=mix(a, b, y // 16 * 16 / HORIZON))
        rnd = random.Random(9)
        if scene == 1:
            d.ellipse([170, 34, 242, 106], fill=(255, 240, 130))
            for x, y, w in ((330, 70, 190), (640, 44, 230), (880, 100, 130)):
                for k in range(6):
                    e, f = x + k * w / 7, y - rnd.random() * 22
                    d.ellipse([e, f, e + w / 3, f + 34], fill=(255, 255, 255))
                d.rectangle([x + 20, y + 14, x + w, y + 26], fill=(214, 236, 250))
            d.rectangle([0, 200, FW, HORIZON], fill=(120, 190, 110))
        else:
            for _ in range(70):
                x, y = rnd.randrange(FW // 4) * 4, rnd.randrange(34) * 4
                d.rectangle([x, y, x + 3, y + 3], fill=rnd.choice(((255, 255, 255), (170, 180, 240), (255, 230, 170))))
            dark = Image.new("L", img.size, 0)          # a crescent: a disc without a second disc
            m = ImageDraw.Draw(dark)
            m.ellipse([720, 30, 790, 100], fill=255)
            m.ellipse([700, 22, 766, 88], fill=0)
            img.paste((250, 246, 214), (0, 0), dark)
            d.rectangle([0, 200, FW, HORIZON], fill=(120, 150, 220))
    return pixel(img, PIXEL).convert("RGB").crop((0, 0, FW, HORIZON))


def hills(scene, i, height, y0):
    """Mountains, moved by 4 pixels a step, at half size"""
    colour, snow = SCENES[scene]["hills"]
    w, h = FW // PIXEL, height // PIXEL
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for x in range(w):
        a = ((x + i) * PIXEL) / 500 * 2 * math.pi
        if scene == 0:
            top = 178 - 34 * abs(math.sin(a)) - 15 * math.sin(4 * a)
        elif scene == 1:
            top = 186 - 14 * math.sin(a) - 9 * math.sin(2 * a + 1)
        else:
            top = 194 - 56 * abs((a / math.pi * 1.5) % 1 - 0.5) * 2 + 14 * abs((a / math.pi * 3.5) % 1 - 0.5) * 2
        top = int((top - y0) / PIXEL)
        d.line([x, top, x, h], fill=colour + (255,))
        if snow and top < 7:
            d.line([x, top, x, min(7, top + 3)], fill=snow + (255,))
    return img.resize((w * 2, h * 2), Image.NEAREST)


def banner(width, word):
    """Two posts and a cloth across the road; width : height = 100 : 42"""
    h = round(width * 0.42)
    n = 4 if width >= 300 else 3 if width >= 150 else 2 if width >= 80 else 1
    q = 1000 * S / 1000
    img = Image.new("RGBA", (1000 * S, 420 * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    box = lambda *v: [int(c * q) for c in v]
    for x in (4, 966):
        d.rectangle(box(x, 0, x + 30, 420), fill=(236, 240, 250))
        for y in range(120, 420, 60):
            d.rectangle(box(x, y, x + 30, y + 30), fill=(230, 40, 60))
    d.rectangle(box(4, 8, 996, 128), fill=(28, 24, 50))
    for k in range(62):                     # a chequered edge above and below
        for row, y in ((0, 8), (1, 24), (0, 96), (1, 112)):
            if (k + row) % 2 == 0:
                d.rectangle(box(4 + 16 * k, y, 20 + 16 * k, y + 16), fill=(255, 255, 255))
    d.rectangle(box(150, 8, 850, 128), fill=(230, 40, 60) if word == "START" else (30, 90, 220))
    d.text((500 * S, 68 * S), word, font=font(104 if word == "START" else 98, "Black"), fill=(255, 255, 255), anchor="mm")
    return pixel(img.resize((width, h), Image.BOX), n)
