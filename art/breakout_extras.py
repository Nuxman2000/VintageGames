"""Symbols on the extras of BREAK BEAT BOX and BREAK BEAT BOX DUO and a background for each of the 8 levels; used by breakout_skin.py and duel_skin.py."""
import math
import random

from PIL import ImageDraw

from breakout_draft import FH, FW, S, glow, gradient, mix, pill, sc

WHITE, RED, SILVER = (255, 255, 255), (255, 70, 60), (205, 216, 236)
CAPS = {"big": (240, 52, 68), "fast": (255, 140, 20), "glue": (40, 180, 70), "three": (0, 168, 206), "slow": (78, 104, 240), "life": (245, 74, 172), "laser": (138, 60, 236), "points": (226, 160, 10)}
ORDER = ("big", "fast", "glue", "three", "slow", "life", "laser")


# ------------------------------------------------------------------------------------------------------------- symbols, 34 high, middle 34, 17
def symbol(img, x, y, kind, z=1.0):
    """x, y = upper left corner of a capsule of 68 x 34; white with a dark rim"""
    d = ImageDraw.Draw(img)
    c = CAPS[kind]
    dark = mix(c, (0, 0, 0), .62)

    def pt(*v):
        return [round(((x if i % 2 == 0 else y) + q * z) * S) for i, q in enumerate(v)]

    def poly(*v, fill=WHITE):
        p = pt(*v)
        d.line(p + p[:4], fill=dark, width=round(3.4 * z * S), joint="curve")
        d.polygon(p, fill=fill)

    def ball(a, b, r, fill=WHITE, rim=1.7):
        d.ellipse(pt(a - r - rim, b - r - rim, a + r + rim, b + r + rim), fill=dark)
        d.ellipse(pt(a - r, b - r, a + r, b + r), fill=fill)

    def bar(a, b, w, h, r, fill=WHITE, rim=1.7):
        d.rounded_rectangle(pt(a - rim, b - rim, a + w + rim, b + h + rim), round((r + rim) * z * S), fill=dark)
        d.rounded_rectangle(pt(a, b, a + w, b + h), round(r * z * S), fill=fill)

    if kind == "big":                           # the paddle grows up and down
        bar(31, 10.5, 6, 13, 3)
        poly(34, 3, 39.5, 8.5, 28.5, 8.5)
        poly(34, 31, 39.5, 25.5, 28.5, 25.5)
    elif kind == "fast":
        for a in (18, 29, 40):
            poly(a, 7, a + 4.5, 7, a + 12, 17, a + 4.5, 27, a, 27, a + 7, 17)
    elif kind == "glue":                        # a drop
        p = [34, 4]
        for i in range(25):
            a = math.radians(-35 + i * 250 / 24)
            p += [34 + 8.6 * math.cos(a), 20.5 + 8.6 * math.sin(a)]
        poly(*p)
        d.arc(pt(28.5, 15, 39.5, 26), 100, 170, fill=c, width=round(1.8 * z * S))
    elif kind == "three":
        for a, q in ((23, 22), (34, 11), (45, 22)):
            ball(a, q, 5.4)
    elif kind == "slow":                        # a snail
        poly(17, 27.5, 47, 27.5, 52, 21, 51, 14.5, 46.5, 14.5, 46, 20, 42, 23, 22, 24)
        for a in (46, 51):
            d.line(pt(a + .3, 15, a + (1.5 if a > 48 else -.5), 8.5), fill=dark, width=round(3.6 * z * S))
            d.line(pt(a + .3, 15, a + (1.5 if a > 48 else -.5), 9), fill=WHITE, width=round(1.7 * z * S))
        ball(31, 15.5, 9.2)
        d.arc(pt(25, 9.5, 37, 21.5), 20, 330, fill=c, width=round(2 * z * S))
        d.arc(pt(28.3, 12.6, 34.3, 18.6), 180, 480, fill=c, width=round(1.8 * z * S))
    elif kind == "life":                        # a heart
        p = []
        for i in range(40):
            a = i * math.tau / 40
            p += [34 + .74 * 16 * math.sin(a) ** 3, 16 - .74 * (13 * math.cos(a) - 5 * math.cos(2 * a) - 2 * math.cos(3 * a) - math.cos(4 * a))]
        poly(*p)
    elif kind == "laser":                       # the paddle shoots two beams
        bar(49, 5, 5.5, 24, 2.7)
        for q in (10.5, 23.5):
            bar(26, q - 1.5, 19, 3, 1.5, (255, 240, 120))
            poly(26, q - 5, 26, q + 5, 14, q, fill=(255, 240, 120))
    elif kind == "points":                      # a star
        p = []
        for i in range(10):
            a, r = -math.pi / 2 + i * math.pi / 5, 12.5 if i % 2 == 0 else 5.6
            p += [34 + r * math.cos(a), 18 + r * math.sin(a)]
        poly(*p)


def capsule(img, x, y, kind, z=1.0):
    pill(img, x, y, 68 * z, 34 * z, CAPS[kind])
    symbol(img, x, y, kind, z)


def gun(img, x, y, h):
    """The two muzzles on the paddle while the laser works; x, y = upper left corner of the paddle"""
    for q in (y + 15, y + h - 15):
        pill(img, x - 9, q - 5, 16, 10, SILVER, 3)
        pill(img, x - 11, q - 3, 7, 6, (255, 220, 60), 2, gloss=False)


def bolt(img, x, y):
    glow(img, (x, y - 4, x + 30, y + 4), (255, 60, 40), 4, .9, "rectangle")
    ImageDraw.Draw(img).rounded_rectangle(sc(x, y - 2.5, x + 30, y + 2.5), 2 * S, fill=(255, 236, 150))


# ----------------------------------------------------------------------------------------------------------------------------- backgrounds
LEVELS = [("hex", (10, 16, 64), (34, 8, 74), (70, 110, 230)), ("plates", (6, 34, 62), (8, 20, 60), (50, 150, 220)), ("circuit", (4, 40, 44), (6, 22, 48), (40, 200, 170)), ("cubes", (34, 10, 70), (12, 12, 62), (150, 90, 240)),
          ("scales", (8, 42, 34), (10, 24, 50), (70, 200, 120)), ("triangles", (58, 10, 52), (24, 8, 62), (230, 80, 170)), ("waves", (8, 24, 70), (4, 44, 70), (60, 170, 240)), ("diamonds", (62, 16, 28), (32, 8, 58), (240, 110, 90))]


def field(n):
    """Background of level n (0-7): the same dark strength everywhere, so that ball and extras stay easy to see"""
    kind, top, bottom, line = LEVELS[n]
    f = gradient(FW * S, FH * S, [top, bottom])
    d, rnd = ImageDraw.Draw(f), random.Random(n + 3)

    def tone(y, k):
        return mix(mix(top, bottom, max(0, min(1, y / FH))), line, k)

    def shape(p, k):
        y = sum(q[1] for q in p) / len(p)
        d.polygon([(round(a * S), round(b * S)) for a, b in p], fill=tone(y, k), outline=tone(y, .30))

    if kind == "hex":
        r = 30
        for j in range(-1, 14):
            for i in range(-1, 24):
                cx, cy = i * r * 1.5, j * r * math.sqrt(3) + (i % 2) * r * math.sqrt(3) / 2
                shape([(cx + (r - 2) * math.cos(a * math.pi / 3), cy + (r - 2) * math.sin(a * math.pi / 3)) for a in range(6)], .10 + .10 * rnd.random())
    elif kind == "plates":                      # riveted steel plates
        for j in range(6):
            for i in range(-1, 11):
                x, y = i * 100 + j % 2 * 50, j * 90 - 4
                d.rounded_rectangle(sc(x + 2, y + 2, x + 98, y + 88), 8 * S, fill=tone(y, .08 + .09 * rnd.random()), outline=tone(y, .30), width=S)
                for a, b in ((11, 11), (89, 11), (11, 79), (89, 79)):
                    d.ellipse(sc(x + a - 2.5, y + b - 2.5, x + a + 2.5, y + b + 2.5), fill=tone(y, .38))
    elif kind == "circuit":
        for _ in range(95):
            x, y = rnd.randrange(0, 50) * 20, rnd.randrange(0, 27) * 20
            p = [(x, y)]
            for _ in range(rnd.randrange(2, 5)):
                a, b = rnd.choice(((1, 0), (1, 0), (0, 1), (0, -1), (1, 1), (1, -1)))
                l = rnd.randrange(1, 5) * 20
                p.append((p[-1][0] + a * l, p[-1][1] + b * l))
            c = tone(y, .13 + .09 * rnd.random())
            d.line([(a * S, b * S) for a, b in p], fill=c, width=3 * S, joint="curve")
            for a, b in (p[0], p[-1]):
                d.ellipse(sc(a - 6, b - 6, a + 6, b + 6), fill=tone(y, .06), outline=c, width=2 * S)
    elif kind == "cubes":
        r = 34
        h = r * math.sqrt(3) / 2
        for j in range(-1, 12):
            for i in range(-1, 18):
                cx, cy = (i + j % 2 * .5) * 2 * h, j * r * 1.5
                p = [(cx + r * math.sin(a * math.pi / 3), cy - r * math.cos(a * math.pi / 3)) for a in range(6)]
                for a, k in ((0, .22), (2, .06), (4, .13)):
                    shape([(cx, cy), p[(a + 5) % 6], p[a], p[a + 1]], k)
    elif kind == "scales":
        for j in range(12, -2, -1):
            for i in range(-1, 18):
                x, y = i * 62 + j % 2 * 31, j * 46
                for r, k in ((31, .10 + .08 * rnd.random()), (20, .07), (9, .15)):
                    d.ellipse(sc(x - r, y - r, x + r, y + r), fill=tone(y, k), outline=tone(y, .28), width=S)
    elif kind == "triangles":
        a, h = 64, 55
        for j in range(10):
            for i in range(-1, 34):
                x, y = i * a / 2, j * h
                up = (i + j) % 2 == 0
                shape([(x, y + h), (x + a, y + h), (x + a / 2, y)] if up else [(x, y), (x + a, y), (x + a / 2, y + h)], .05 + .15 * rnd.random())
    elif kind == "waves":
        for j in range(-2, 19):
            p = [(x, j * 32 + 13 * math.sin(x / 58 + j * .9)) for x in range(0, FW + 11, 10)]
            y = j * 32
            d.polygon([(a * S, b * S) for a, b in p] + [(FW * S, (y + 80) * S), (0, (y + 80) * S)], fill=tone(y, .06 + .11 * (j % 3) / 2))
            d.line([(a * S, b * S) for a, b in p], fill=tone(y, .30), width=2 * S)
    else:
        for j in range(-1, 14):
            for i in range(-1, 16):
                x, y = (i + j % 2 * .5) * 70, j * 42
                shape([(x, y - 40), (x + 33, y), (x, y + 40), (x - 33, y)], .06 + .12 * rnd.random())
                shape([(x, y - 17), (x + 14, y), (x, y + 17), (x - 14, y)], .20)
    return f
