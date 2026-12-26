"""The pictures of Coast Run, src/road_pictures.h: python road_pictures.py ART_DIR CARS_DIR OUT_H

CARS_DIR: the pictures of the cars, calculated by road_cars.cpp (compile it, then: road_cars CARS_DIR). A sheet with
all pictures (sheet.png, skies.png) goes into the folder of OUT_H.

Plants are drawn pixel by pixel, signs and houses four times larger and then reduced. Every picture has its own
64 colours (0 = nothing, 1 = shadow), so that one pixel is one byte.
"""
import glob, math, os, random, sys
art, cars, out = sys.argv[1:]
sys.path.insert(0, art)
from PIL import Image, ImageDraw, ImageEnhance
import racer_scenes as rs
from breakout_draft import font

S = 4
def canvas(w, h):
    i = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0)); return i, ImageDraw.Draw(i)
def blank(w, h):
    i = Image.new("RGBA", (w, h), (0, 0, 0, 0)); return i, ImageDraw.Draw(i)
def hard(img, step=8):
    img = img.convert("RGBA"); px = img.load()
    for y in range(img.height):
        for x in range(img.width):
            r, g, b, a = px[x, y]
            px[x, y] = tuple(min(255, (c + step // 2) // step * step) for c in (r, g, b)) + (255,) if a > 128 else (0, 0, 0, 110) if a > 50 else (0, 0, 0, 0)
    return img
def reduce(img, w): return hard(img.resize((w, max(1, round(img.height * w / img.width))), Image.BOX))
def trim(i):                              # keeps the foot in the middle
    b = i.getbbox(); m = max(i.width / 2 - b[0], b[2] - i.width / 2); return i.crop((int(i.width / 2 - m), b[1], int(i.width / 2 + m), b[3]))
B = lambda *v: [int(c * S) for c in v]
def mix(a, b, t): return tuple(round(x + (y - x) * t) for x, y in zip(a, b))

# --- plants ---------------------------------------------------------------------------------------------------------
GREEN = ((14, 52, 34), (22, 80, 40), (36, 116, 48), (70, 158, 58), (132, 200, 78))
OLIVE = ((40, 50, 24), (62, 76, 30), (94, 108, 40), (134, 146, 56), (180, 186, 84))
DEEP = ((8, 40, 36), (12, 64, 48), (22, 96, 62), (44, 134, 78), (96, 180, 98))
AMBER = ((94, 34, 14), (150, 56, 16), (208, 92, 22), (240, 142, 36), (255, 198, 78))
RUST = ((74, 16, 22), (120, 24, 26), (172, 42, 30), (214, 76, 42), (246, 128, 66))
GOLD = ((110, 74, 12), (160, 112, 18), (212, 160, 30), (244, 204, 58), (255, 236, 126))
PINK = ((120, 40, 84), (176, 66, 118), (224, 110, 156), (246, 160, 190), (255, 214, 226))
LIME = ((30, 74, 26), (52, 110, 32), (90, 152, 40), (142, 194, 58), (200, 230, 102))

def foliage(d, blobs, pal, seed, leaf=1.0):
    """Clumps of leaves, lit from the upper right"""
    rnd = random.Random(seed)
    def marks(x, y, r, n, col, squash=1.0):
        for _ in range(int(n)):
            a, q = rnd.random() * 2 * math.pi, r * math.sqrt(rnd.random())
            u, v = int(x + math.cos(a) * q), int(y + math.sin(a) * q * squash)
            k = rnd.random()
            w, h = (2, 1) if k < .4 else (1, 2) if k < .7 else (2, 2) if k < .9 else (3, 1)
            d.rectangle([u, v, u + w - 1, v + h - 1], fill=col)
    for x, y, r in blobs:                 # everything dark first, with a ragged edge
        d.ellipse([x - r * .9, y - r * .86, x + r * .9, y + r * .86], fill=pal[0]); marks(x, y, r * 1.08, r * r * .5 * leaf, pal[0], .95); marks(x, y, r * .98, r * r * .5 * leaf, pal[1], .95)
    for x, y, r in blobs:
        for i in (1, 2, 3, 4):
            q = r * (1.0 - .17 * i)
            marks(x + r * .10 * i, y - r * .13 * i, q, q * q * (.95, .8, .55, .42)[i - 1] * leaf, pal[i], .85)

def trunk(d, x, y0, y1, w0, w1, col, lean=0, seed=1):
    rnd = random.Random(seed)
    for y in range(int(y1), int(y0)):
        t = (y0 - y) / (y0 - y1); w = w0 + (w1 - w0) * t; c = x + lean * t
        for u in range(int(c - w / 2), int(c + w / 2) + 1):
            k = (u - c) / w + .5 + (rnd.random() - .5) * .35
            d.point((u, y), fill=mix(mix(col, (0, 0, 0), .5), mix(col, (255, 230, 190), .3), max(0, min(1, k))))

def tree(kind, seed, pal, bark=(112, 78, 50), w=130, h=150):
    i, d = blank(w, h); r = random.Random(seed); m = w / 2
    d.ellipse([m - w * .30, h - 7, m + w * .42, h - 1], fill=(0, 0, 0, 110))
    if kind == "round":
        trunk(d, m, h - 3, h * .45, 9, 6, bark, 0, seed)
        for s in (-1, 1): trunk(d, m + s * 2, h * .66, h * .45, 4, 2, bark, s * w * .16, seed)
        bl = [(m + (r.random() - .5) * 8, h * .24, w * .23), (m - w * .22, h * .40, w * .19), (m + w * .22, h * .38, w * .2), (m, h * .44, w * .2), (m + (r.random() - .5) * w * .4, h * .30, w * .17)]
    elif kind == "tall":
        trunk(d, m, h - 3, h * .55, 7, 5, bark, 0, seed)
        bl = [(m + (r.random() - .5) * 7, h * (.12 + .085 * k), w * (.08 + .035 * min(k, 3))) for k in range(8)]
    elif kind == "wide":                  # umbrella pine / acacia
        trunk(d, m, h - 3, h * .30, 8, 5, bark, w * .05, seed)
        for s in (-1, 1): trunk(d, m, h * .55, h * .27, 4, 2, bark, s * w * .25, seed)
        bl = [(m + k * w * .115, h * (.20 + .02 * abs(k)), w * (.15 - .013 * abs(k))) for k in range(-3, 4)]
    elif kind == "birch":
        for x, l in ((m - 4, -8), (m + 6, 7)):
            trunk(d, x, h - 3, h * .18, 5, 3, (214, 208, 196), l, seed)
            for _ in range(16):
                y = r.randrange(int(h * .3), h - 6); d.line([x - 2 + l * (h - y) / h, y, x + l * (h - y) / h, y], fill=(50, 44, 48))
        bl = [(m + (r.random() - .5) * w * .5, h * (.14 + .055 * k), w * .12) for k in range(8)]
    foliage(d, bl, pal, seed); return i

def bush(seed, pal, flower=None, w=80, h=44):
    i, d = blank(w, h); r = random.Random(seed)
    d.ellipse([w * .08, h - 8, w * .96, h - 1], fill=(0, 0, 0, 110))
    foliage(d, [(w * (.2 + .15 * k), h * (.62 - .2 * r.random()), w * (.13 + .05 * r.random())) for k in range(5)] + [(w * .5, h * .42, w * .19)], pal, seed)
    if flower:
        px = i.load()
        for _ in range(60):
            x, y = r.randrange(5, w - 5), r.randrange(4, h - 9)
            if px[x, y][3] == 255: d.rectangle([x, y, x + 1, y + 1], fill=flower); d.point((x, y), fill=mix(flower, (255, 255, 255), .5))
    return i

def palm(seed, lean, w=150, h=170, pal=GREEN):
    i, d = blank(w, h); r = random.Random(seed); m = w / 2; top = (m + lean, h * .30)
    d.ellipse([m - 14, h - 7, m + 40, h - 1], fill=(0, 0, 0, 110))
    for y in range(int(top[1]), h - 3):
        t = (h - 3 - y) / (h - 3 - top[1]); c = m + lean * t ** 1.7; q = 4.6 - 1.7 * t + (3 if t < .05 else 0)
        ring = (y + int(2 * math.sin(y))) % 6 < 2
        for u in range(int(c - q), int(c + q) + 1):
            k = (u - c) / q * .5 + .5
            d.point((u, y), fill=mix(mix((78, 50, 40), (222, 176, 126), k), (54, 34, 32), .45 if ring else 0))
    fronds = [(a + r.random() * 14 - 7, .82 + r.random() * .3) for a in (196, 222, 250, 285, 318, 344, 170, 10, 208, 332, 268)]
    for n, (a, l) in enumerate(fronds):   # a bow with leaves that hang down on both sides
        far = n < 3; ln = w * .43 * l; e = math.radians(a)
        dx, dy = math.cos(e) * ln, math.sin(e) * ln * .62
        last = top
        for k in range(1, 27):
            t = k / 26; x = top[0] + dx * t; y = top[1] + dy * (2 * t - t * t) * .9 + (24 + 16 * abs(math.cos(e))) * t ** 2.4
            hang = (1 - abs(t - .45) * 1.5) * 15 + 3
            shade = 0 if far else 1 + (n % 2)
            d.line([x, y, x + dx / ln * 5 - 1, y + hang], fill=pal[shade]); d.line([x, y, x + dx / ln * 6, y + hang * .55], fill=pal[min(4, shade + 1)])
            if not far and k % 2: d.line([x, y - 1, x + dx / ln * 5, y - 3 + 3 * t], fill=pal[min(4, shade + 2)])
            d.line([last, (x, y)], fill=pal[min(4, shade + 2)]); last = (x, y)
    for x, y in ((-3, 3), (3, 4), (0, 6)): d.ellipse([top[0] + x - 2, top[1] + y - 2, top[0] + x + 2, top[1] + y + 2], fill=(112, 66, 34)); d.point((top[0] + x + 1, top[1] + y - 1), fill=(190, 130, 76))
    return i

def fir(seed, snow, slim=1.0, w=110, h=160, pal=DEEP):
    i, d = blank(w, h); r = random.Random(seed); m = w / 2
    d.ellipse([m - w * .34, h - 8, m + w * .42, h - 1], fill=(0, 0, 0, 110)); trunk(d, m, h - 3, h - 22, 8, 7, (92, 62, 48), 0, seed)
    rows = 9
    for k in range(rows - 1, -1, -1):     # layers of branches from below to the tip
        y0 = 4 + k * (h - 34) / rows; half = (6 + k * (w * .43) / rows) * slim; deep = (h - 34) / rows * 1.75
        for x in range(int(-half), int(half) + 1):
            t = abs(x) / half; end = y0 + deep * (.42 + .58 * t) + r.random() * 5 - (x % 5 == 0) * 3; start = y0 + deep * .75 * t ** 1.3
            for y in range(int(start), int(end)):
                q = (y - start) / max(1, end - start); lit = .55 + .45 * x / half - q * .8 + (r.random() - .5) * .5
                c = pal[max(0, min(4, int(lit * 4.2)))]
                if snow and q < snow * (.5 + r.random() * .6): c = (250, 252, 255) if x > -half * .35 else (190, 206, 240)
                d.point((m + x, y), fill=c)
    return i

def cactus(kind):
    i, d = blank(80, 130); g = ((30, 72, 48), (46, 108, 60), (80, 146, 76), (142, 190, 104))
    d.ellipse([18, 122, 76, 129], fill=(0, 0, 0, 110))
    def limb(x, y0, y1, w):
        for y in range(y0, y1):
            q = w * math.sqrt(max(0, 1 - max(0, (y0 + w - y) / w) ** 2))
            for u in range(int(x - q), int(x + q) + 1):
                k = (u - x) / w * .5 + .5; d.point((u, y), fill=g[max(0, min(3, int(k * 3.2) - (1 if (u - int(x)) % 3 == 0 else 0)))])
                if (u - int(x)) % 3 == 0 and y % 5 == 0: d.point((u, y), fill=(236, 226, 180))
    if kind == 0:
        limb(20, 46, 78, 6); [limb(x, 72, 82, 6) for x in range(20, 38, 2)]; limb(62, 32, 66, 6); [limb(x, 60, 70, 6) for x in range(44, 62, 2)]; limb(40, 6, 126, 9)
    else:
        for x, y, w in ((26, 70, 9), (54, 60, 10), (40, 48, 11)): limb(x, y, 126, w)
        for x, y in ((40, 48), (54, 60), (26, 70)): d.ellipse([x - 3, y - 3, x + 3, y + 2], fill=(236, 70, 120))
    return i
def rock(seed, a, b, w=100, h=60):
    i, d = blank(w, h); r = random.Random(seed); d.ellipse([6, h - 10, w - 1, h - 1], fill=(0, 0, 0, 110))
    tops = [(x, h - 6 - (h - 14) * math.sin(math.pi * (x / w * .9 + .05)) ** .6 * (.72 + .28 * r.random())) for x in range(6, w - 5, 11)]
    def top(x):
        k = max(0, min(len(tops) - 2, int((x - 6) / 11))); t = (x - tops[k][0]) / 11; return tops[k][1] * (1 - t) + tops[k + 1][1] * t, k
    for x in range(6, w - 8):
        y0, k = top(x); slope = tops[k + 1][1] - tops[k][1]
        for y in range(int(y0), h - 4): d.point((x, y), fill=mix(a, b, max(0, min(1, .45 + slope * .05 - (y - y0) / h * .55 + (r.random() - .5) * .16 + (.1 if (y + x // 5) % 9 < 2 else 0)))))
    return i
def grass(seed, pal, w=60, h=26, flowers=()):
    i, d = blank(w, h); r = random.Random(seed)
    for _ in range(90):
        x = w * (.12 + .76 * r.random()); l = h * (.35 + .6 * r.random()) * (1 - abs(x / w - .5)); d.line([x, h - 1, x + (x / w - .5) * 16 + r.random() * 4 - 2, h - 1 - l], fill=pal[r.randrange(1, 5)])
    for _ in range(14 if flowers else 0): x, y = r.randrange(8, w - 8), r.randrange(3, h - 9); d.rectangle([x, y, x + 1, y + 1], fill=r.choice(flowers))
    return i
def fern(seed, w=100, h=60):
    i, d = blank(w, h); r = random.Random(seed)
    for n, a in enumerate((200, 340, 220, 320, 240, 300, 262, 280)):
        e = math.radians(a + r.random() * 10); last = (w / 2, h - 3)
        for k in range(1, 22):
            t = k / 21; x = w / 2 + math.cos(e) * w * .5 * t; y = h - 3 + math.sin(e) * h * .95 * t + 22 * t ** 2.5; q = 9 * (1 - t) + 1
            c = LIME[1 + n % 3 + (k % 2)]; d.line([x, y, x - q * .3, y + q], fill=c); d.line([x, y, x + q * .5, y - q * .7], fill=LIME[min(4, 2 + n % 3)]); d.line([last, (x, y)], fill=LIME[0]); last = (x, y)
    return i

# --- things ---------------------------------------------------------------------------------------------------------
def parasol(a, b, chair):
    i, d = canvas(120, 110); d.ellipse(B(14, 94, 116, 109), fill=(0, 0, 0, 110))
    d.rectangle(B(16, 91, 70, 97), fill=chair); d.polygon(B(66, 91, 92, 72, 98, 76, 74, 98), fill=mix(chair, (0, 0, 0), .2)); [d.rectangle(B(x, 97, x + 3, 104), fill=(240, 240, 240)) for x in (20, 64)]
    d.rectangle(B(57, 30, 61, 101), fill=(230, 226, 220))
    for k in range(8): d.pieslice(B(6, 4, 112, 82), 180 + 22.5 * k, 202.5 + 22.5 * k, fill=mix(a if k % 2 else b, (0, 0, 0), .24 - .035 * k))
    d.pieslice(B(6, 34, 112, 52), 180, 360, fill=mix(a, (0, 0, 0), .45)); return trim(i)
def shack(word, wall, roof, sign):
    i, d = canvas(200, 170); d.ellipse(B(14, 156, 198, 169), fill=(0, 0, 0, 110))
    for x in (34, 160): d.rectangle(B(x, 120, x + 8, 166), fill=(110, 70, 44))
    d.rectangle(B(24, 66, 178, 136), fill=wall)
    for y in range(74, 136, 8): d.line(B(24, y, 178, y), fill=mix(wall, (0, 0, 0), .22), width=S)
    d.rectangle(B(44, 80, 158, 112), fill=(50, 30, 60)); d.rectangle(B(38, 112, 164, 119), fill=(250, 246, 240)); d.ellipse(B(92, 84, 106, 98), fill=(226, 170, 130)); d.rectangle(B(88, 98, 110, 112), fill=(250, 250, 250))
    for x, c in ((56, (255, 214, 60)), (70, (240, 90, 90)), (126, (120, 220, 110)), (142, (250, 150, 60))): d.rectangle(B(x, 98, x + 7, 112), fill=c)
    d.polygon(B(6, 72, 196, 72, 166, 28, 36, 28), fill=roof); r = random.Random(3)
    for _ in range(170): x = 40 + r.random() * 124; y = 30 + r.random() * 34; d.line(B(x, y, x + (x - 100) * .12, y + 8), fill=mix(roof, r.choice(((0, 0, 0), (255, 240, 190))), .3), width=S)
    d.rounded_rectangle(B(50, 2, 152, 30), 5 * S, fill=sign, outline=(255, 246, 230), width=2 * S); d.text((101 * S, 16 * S), word, font=FONT(21), fill="white", anchor="mm"); return trim(i)
def FONT(px):                             # px = height of the type on the reduced picture
    from breakout_draft import S as big
    return font(px * S / big, 'Black')

def hay():
    i, d = canvas(110, 90); d.ellipse(B(0, 74, 110, 89), fill=(0, 0, 0, 110)); d.rounded_rectangle(B(20, 8, 104, 84), 24 * S, fill=(176, 126, 44)); d.ellipse(B(6, 8, 78, 84), fill=(232, 190, 84)); r = random.Random(2)
    for _ in range(260): x, y = 40 + r.random() * 60, 12 + r.random() * 66; d.line(B(x, y, x + 5, y + 1), fill=r.choice(((210, 160, 60), (150, 104, 36), (240, 204, 100))), width=S)
    for q in (32, 26, 20, 14, 8): d.ellipse(B(42 - q, 46 - q, 42 + q, 46 + q), outline=(186, 138, 48), width=2 * S)
    return trim(i)
def mill(old):
    i, d = canvas(220, 300); wall, side = ((120, 76, 58), (84, 50, 44)) if old else ((246, 240, 226), (200, 190, 186)); d.ellipse(B(50, 288, 190, 299), fill=(0, 0, 0, 110))
    d.polygon(B(70, 296, 152, 296, 134, 120, 88, 120), fill=wall); d.polygon(B(70, 296, 96, 296, 100, 120, 88, 120), fill=side)
    if old:
        for y in range(128, 294, 9): d.line(B(74, y, 150, y), fill=side, width=S)
        d.rectangle(B(56, 216, 166, 222), fill=(240, 236, 226)); [d.line(B(x, 204, x, 218), fill=(240, 236, 226), width=2 * S) for x in range(58, 168, 12)]; d.line(B(56, 205, 166, 205), fill=(240, 236, 226), width=2 * S)
    d.polygon(B(80, 124, 142, 124, 128, 92, 96, 92), fill=(70, 110, 84) if old else (190, 70, 60)); d.rectangle(B(100, 258, 122, 296), fill=(60, 110, 90) if old else (120, 70, 50)); [d.rectangle(B(104, y, 118, y + 16), fill=(250, 236, 170)) for y in (150, 184)]
    for k in range(4):
        a = math.radians(28 + 90 * k); c, s = math.cos(a), math.sin(a); p = lambda u, v: (int((111 + c * u - s * v) * S), int((118 + s * u + c * v) * S))
        d.polygon([p(18, 0), p(108, 0), p(108, 24), p(18, 20)], fill=(236, 226, 206)); d.line([p(0, 0), p(110, 0)], fill=(110, 70, 50), width=5 * S)
        for u in range(24, 108, 12): d.line([p(u, 0), p(u, 22)], fill=(150, 116, 96), width=2 * S)
        d.line([p(18, 11), p(108, 12)], fill=(150, 116, 96), width=2 * S)
    d.ellipse(B(103, 110, 119, 126), fill=(80, 50, 44)); return trim(i)
def house(wall, roof, lit, snow=False):
    i, d = canvas(240, 180); dark = mix(wall, (0, 0, 0), .3); d.ellipse(B(10, 168, 238, 179), fill=(0, 0, 0, 110))
    d.rectangle(B(24, 84, 216, 175), fill=wall)
    for y in range(92, 175, 9): d.line(B(24, y, 216, y), fill=dark, width=S)
    for x in (48, 158): d.rectangle(B(x - 5, 105, x + 39, 145), fill=mix(wall, (255, 255, 255), .5)); d.rectangle(B(x, 110, x + 34, 140), fill=lit); d.line(B(x + 17, 110, x + 17, 140), fill=dark, width=3 * S); d.line(B(x, 125, x + 34, 125), fill=dark, width=2 * S)
    d.rectangle(B(104, 114, 138, 175), fill=mix(roof, (0, 0, 0), .3)); d.ellipse(B(128, 142, 133, 147), fill=(250, 220, 120)); d.rectangle(B(168, 10, 190, 60), fill=(140, 90, 80))
    d.polygon(B(4, 92, 236, 92, 190, 26, 50, 26), fill=roof)
    for k, y in enumerate(range(34, 92, 9)): d.line(B(50 - (y - 26) * .7, y, 190 + (y - 26) * .7, y), fill=mix(roof, (0, 0, 0), .18), width=2 * S)
    if snow: d.polygon(B(4, 90, 236, 90, 190, 24, 50, 24), fill=(244, 248, 255)); d.polygon(B(4, 90, 236, 90, 226, 78, 14, 78), fill=(196, 210, 242)); d.rectangle(B(164, 4, 194, 14), fill=(250, 252, 255)); [d.polygon(B(x, 90, x + 6, 90, x + 3, 100), fill=(220, 236, 255)) for x in range(10, 230, 13)]
    return trim(i)
def snowman():
    i, d = canvas(90, 140); d.ellipse(B(6, 126, 88, 139), fill=(0, 0, 0, 110))
    for x, y, r in ((45, 104, 32), (45, 62, 23), (45, 32, 16)): d.ellipse(B(x - r, y - r, x + r, y + r), fill=(176, 192, 230)); d.ellipse(B(x - r * .8, y - r, x + r, y + r * .8), fill=(222, 232, 250)); d.ellipse(B(x - r * .4, y - r * .9, x + r * .9, y + r * .4), fill=(252, 253, 255))
    d.rectangle(B(31, 0, 59, 18), fill=(40, 34, 60)); d.rectangle(B(24, 16, 66, 21), fill=(40, 34, 60)); d.rectangle(B(29, 44, 62, 52), fill=(230, 50, 60)); d.rectangle(B(54, 50, 62, 74), fill=(200, 40, 50)); d.polygon(B(43, 32, 43, 38, 62, 37), fill=(250, 140, 40)); [d.rectangle(B(x, 25, x + 4, 29), fill=(30, 26, 44)) for x in (38, 50)]; [d.line(B(*v), fill=(100, 66, 50), width=3 * S) for v in ((24, 60, 2, 44), (66, 60, 88, 46))]; return trim(i)
def arrow(right):
    i, d = canvas(110, 120); [d.rectangle(B(x, 60, x + 7, 118), fill=(140, 140, 152)) for x in (22, 80)]
    d.rectangle(B(2, 2, 108, 74), fill=(250, 246, 240)); d.rectangle(B(7, 7, 103, 69), fill=(216, 34, 46))
    for x in (14, 43, 72):
        q = [x, 13, x + 12, 13, x + 26, 38, x + 12, 63, x, 63, x + 14, 38]
        if not right: q = [110 - v if n % 2 == 0 else v for n, v in enumerate(q)]
        d.polygon(B(*q), fill=(250, 246, 240))
    return trim(i)
def tower(seed, wall, lit, w, h, sign=None):
    i, d = blank(w, h); r = random.Random(seed); d.rectangle([4, 10, w - 5, h - 1], fill=wall); d.rectangle([4, 10, 12, h - 1], fill=mix(wall, (0, 0, 0), .35)); d.rectangle([w // 2 - 8, 4, w // 2 + 8, 10], fill=mix(wall, (0, 0, 0), .3)); d.line([w // 2, 0, w // 2, 4], fill=(255, 60, 60))
    for y in range(15, h - 16, 6):
        for x in range(16, w - 9, 6): d.rectangle([x, y, x + 3, y + 3], fill=r.choice(lit) if r.random() < .5 else mix(wall, (0, 0, 0), .45))
    d.rectangle([4, h - 14, w - 5, h - 1], fill=mix(wall, (0, 0, 0), .5)); [d.rectangle([x, h - 12, x + 9, h - 3], fill=(255, 220, 130)) for x in range(10, w - 16, 13)]; d.line([4, h - 15, w - 5, h - 15], fill=(255, 80, 170))
    if sign:
        d.rectangle([w - 20, 26, w - 6, 26 + 13 * len(sign)], fill=(24, 12, 40), outline=(255, 70, 170)); f = FONT(14 / S)
        for n, c in enumerate(sign): d.text((w - 13, 33 + 13 * n), c, font=f, fill=(90, 240, 255), anchor="mm")
    return i
def lamp(side):
    i, d = blank(70, 150); m = 35; d.rectangle([m - 1, 8, m + 1, 149], fill=(120, 124, 144)); d.line([m + 1, 8, m + 1, 149], fill=(190, 194, 214)); d.rectangle([m - 3, 140, m + 3, 149], fill=(70, 72, 90)); d.line([m, 8, m + side * 24, 5], fill=(150, 154, 176), width=2)
    x = m + side * 24; d.rectangle([x - 7, 4, x + 7, 7], fill=(70, 72, 90)); d.rectangle([x - 6, 8, x + 6, 10], fill=(255, 246, 190)); return i
def temple():
    i, d = blank(150, 100); d.ellipse([4, 90, 149, 99], fill=(0, 0, 0, 110)); r = random.Random(5)
    for k in range(6):
        y, q = 94 - k * 14, 68 - k * 10; d.rectangle([75 - q, y - 14, 75 + q, y], fill=(150, 146, 120)); d.rectangle([75 - q, y - 14, 75 + q, y - 11], fill=(200, 194, 158)); d.rectangle([75 - q, y - 3, 75 + q, y], fill=(98, 98, 86))
        for _ in range(26): x, z = 75 - q + r.random() * 2 * q, y - 12 + r.random() * 9; d.rectangle([x, z, x + 4, z + 1], fill=r.choice(((112, 112, 94), (84, 120, 60), (176, 170, 138))))
    d.rectangle([64, 24, 86, 94], fill=(118, 114, 98)); [d.line([64, y, 86, y], fill=(180, 174, 142)) for y in range(26, 94, 4)]; d.rectangle([68, 12, 82, 24], fill=(30, 26, 34)); return i
def board(design):
    """An advertising board, 150 x 112, all for the games and sounds of the plugins"""
    i, d = canvas(150, 112); f = lambda px: FONT(px)
    for x in (30, 114): d.rectangle(B(x, 70, x + 6, 111), fill=(110, 84, 66)); d.rectangle(B(x + 4, 70, x + 6, 111), fill=(150, 118, 92))
    d.rectangle(B(0, 2, 150, 78), fill=(92, 88, 100)); d.rectangle(B(3, 5, 147, 75), fill=(240, 238, 232)); x0, y0, x1, y1 = 5, 7, 145, 73
    def back(a, b):
        for y in range(y0, y1): d.rectangle(B(x0, y, x1, y + 1), fill=mix(a, b, (y - y0) / (y1 - y0)))
    def t(x, y, s, px, c, sh=(20, 14, 40), anchor="mm"):
        if sh: d.text(((x + 1.6) * S, (y + 1.6) * S), s, font=f(px), fill=sh, anchor=anchor)
        d.text((x * S, y * S), s, font=f(px), fill=c, anchor=anchor)
    if design == 0:                       # Vintage Games
        back((60, 20, 120), (230, 60, 140)); [d.line(B(5, 62 - k * k * .9, 145, 62 - k * k * .9), fill=(120, 220, 255), width=S) for k in range(0, 0)]; t(75, 28, "VINTAGE", 30, (255, 222, 80)); t(75, 56, "GAMES", 32, (120, 236, 255))
    elif design == 1:                     # Pinball
        back((190, 60, 24), (250, 168, 50)); t(56, 27, "PIN", 32, (255, 246, 220)); t(66, 56, "BALL", 32, (255, 246, 220)); d.ellipse(B(106, 14, 138, 46), fill=(150, 156, 172)); d.ellipse(B(108, 15, 134, 40), fill=(206, 212, 226)); d.ellipse(B(114, 19, 122, 27), fill="white"); t(122, 60, "1978", 17, (90, 24, 20), None)
    elif design == 2:                     # Beat Belt
        back((44, 48, 56), (74, 78, 90)); [d.polygon(B(x, 66, x + 7, 66, x + 13, 73, x + 6, 73), fill=(255, 206, 40)) for x in range(5, 138, 14)]; t(75, 23, "BEAT BELT", 26, (255, 206, 40)); [d.rounded_rectangle(B(x, 39, x + 24, 61), 4 * S, fill=c) for x, c in ((12, (230, 50, 60)), (46, (60, 130, 250)), (80, (170, 90, 240)), (114, (250, 210, 60)))]
    elif design == 3:                     # Break Beat Box
        back((16, 24, 70), (30, 60, 140)); [d.rectangle(B(8 + 17 * n, 10 + 9 * m, 23 + 17 * n, 17 + 9 * m), fill=((240, 70, 80), (250, 170, 50), (90, 210, 110))[m]) for n in range(8) for m in range(3) if (n * 3 + m) % 7]; t(75, 48, "BREAK BEAT", 21, "white"); t(75, 65, "BOX", 19, (120, 236, 255))
    elif design == 4:                     # Scope Tennis
        back((6, 26, 20), (10, 46, 34)); [d.line(B(x, 7, x, 73), fill=(20, 80, 58), width=S) for x in range(19, 145, 14)]; [d.line(B(5, y, 145, y), fill=(20, 80, 58), width=S) for y in range(18, 73, 13)]; d.rectangle(B(12, 24, 16, 48), fill=(130, 255, 170)); d.rectangle(B(134, 34, 138, 58), fill=(130, 255, 170)); d.rectangle(B(100, 12, 105, 17), fill=(200, 255, 220)); t(75, 30, "SCOPE", 25, (130, 255, 170), None); t(75, 54, "TENNIS", 25, (130, 255, 170), None)
    elif design == 5:                     # radio
        back((255, 210, 70), (255, 150, 60)); t(58, 24, "RADIO", 25, "white", (170, 50, 40)); t(58, 50, "NUXMAN", 23, (170, 30, 60), None); d.text((58 * S, 67 * S), "88.6 FM", font=f(12), fill=(90, 30, 50), anchor="mm"); [d.arc(B(122 - r, 30 - r, 122 + r, 30 + r), 300, 420, fill=(170, 30, 60), width=3 * S) for r in (8, 14, 20)]; d.polygon(B(110, 70, 122, 28, 134, 70, 129, 70, 122, 42, 115, 70), fill=(90, 30, 50))
    elif design == 6:                     # food
        back((250, 246, 232), (250, 226, 180)); t(98, 26, "BURGER", 19, (200, 40, 40), None); t(98, 48, "2 KM", 25, (40, 40, 60), None); d.pieslice(B(12, 14, 62, 58), 180, 360, fill=(226, 150, 66)); d.rectangle(B(10, 37, 64, 43), fill=(90, 180, 70)); d.rectangle(B(12, 43, 62, 51), fill=(110, 60, 40)); d.rounded_rectangle(B(12, 51, 62, 62), 5 * S, fill=(226, 150, 66)); [d.ellipse(B(x, y, x + 3, y + 2), fill=(255, 240, 200)) for x, y in ((24, 24), (34, 19), (44, 24), (50, 30), (32, 29))]
    elif design == 7:                     # WaveChip
        back((40, 50, 150), (110, 110, 220)); t(75, 24, "WAVECHIP", 26, (190, 190, 255)); p = []; [p.extend(((14 + 15 * k, 62 if k % 2 else 40), (29 + 15 * k, 62 if k % 2 else 40))) for k in range(8)]; d.line([(int(a * S), int(b * S)) for a, b in p], fill=(255, 255, 255), width=3 * S)
    elif design == 8:                     # motel, for the night
        back((18, 10, 40), (40, 16, 70)); d.rounded_rectangle(B(12, 13, 138, 67), 9 * S, outline=(255, 70, 170), width=3 * S); t(75, 32, "MOTEL", 30, (120, 240, 255), None); t(75, 56, "OPEN 24 H", 14, (255, 214, 80), None)
    elif design == 9:                     # vinyl
        back((230, 60, 60), (170, 30, 60)); d.ellipse(B(8, 11, 66, 69), fill=(24, 20, 30)); [d.ellipse(B(37 - r, 40 - r, 37 + r, 40 + r), outline=(64, 58, 74), width=S) for r in (25, 21, 17)]; d.ellipse(B(27, 30, 47, 50), fill=(255, 206, 60)); d.ellipse(B(35, 38, 39, 42), fill=(24, 20, 30)); t(106, 29, "FRESH", 21, "white"); t(106, 53, "BEATS", 21, "white")
    d.rectangle(B(0, 76, 150, 79), fill=(60, 56, 68)); return trim(i)
def puff(c, w, h): i, d = blank(w, h); d.ellipse([0, 0, w - 1, h - 1], fill=c); d.ellipse([w * .3, h * .1, w * .85, h * .6], fill=mix(c, (255, 255, 255), .5)); return i

# --- cars -----------------------------------------------------------------------------------------------------------
def read_car(name):
    f = glob.glob(os.path.join(cars, name + "_*x*.rgba"))[0]; w, h = map(int, f[:-5].split("_")[-1].split("x"))
    i = Image.frombytes("RGBA", (w, h), open(f, "rb").read()); k = 146 / w if name.startswith("own") else .25   # your car: exactly as large as it is shown
    i = i.resize((round(w * k), round(h * k)), Image.BOX); a = i.getchannel("A")
    i = ImageEnhance.Contrast(ImageEnhance.Color(i.convert("RGB")).enhance(1.12)).enhance(1.10).convert("RGBA"); i.putalpha(a)
    return hard(i, 6)

L = []                                    # name, picture, width in metres, group of colours
def add(name, img, metres, group=None): L.append((name, img, metres, group or name))
def plant(name, i, metres): i2 = trim(i); add(name, hard(i2, 2), metres * i2.width / i.width)
for n, (s, l) in enumerate(((1, 20), (2, -16), (3, 6))): plant("Palm%d" % n, palm(s, l), 8.2)
for n, a in enumerate((("round", 11, GREEN), ("round", 12, LIME), ("tall", 13, DEEP), ("wide", 14, GREEN), ("birch", 15, LIME), ("round", 16, AMBER), ("round", 17, RUST), ("tall", 18, GOLD), ("birch", 19, GOLD), ("round", 20, PINK), ("wide", 21, OLIVE), ("round", 22, DEEP))): plant("Tree%d" % n, tree(*a), 7.4)
for n, a in enumerate(((31, .5, 1.0), (32, .7, .8), (33, 0, 1.0), (34, 0, .75))): plant("Fir%d" % n, fir(*a), 5.6)
for n, a in enumerate(((41, GREEN), (42, LIME, (255, 220, 60)), (43, GREEN, (240, 70, 120)), (44, OLIVE), (45, RUST), (46, GOLD), (47, ((110, 130, 180), (150, 172, 216), (196, 212, 242), (230, 238, 252), (255, 255, 255))), (48, DEEP, (250, 120, 50)))): plant("Bush%d" % n, bush(*a), 3.3)
for n, a in enumerate(((51, LIME), (52, OLIVE), (53, GREEN, 60, 26, ((255, 90, 90), (255, 220, 70), (250, 250, 255))), (54, GOLD))): plant("Grass%d" % n, grass(*a), 2.2)
plant("Cactus0", cactus(0), 3.6); plant("Cactus1", cactus(1), 2.8); plant("Fern", fern(61), 3.8)
plant("Rock0", rock(71, (96, 44, 40), (236, 150, 96)), 4.2); plant("Rock1", rock(72, (70, 74, 96), (214, 220, 236)), 3.6); plant("Rock2", rock(73, (52, 62, 54), (160, 168, 140)), 3.4)
def thing(name, i, px, metres): add(name, reduce(i, px), metres)
thing("Shade0", parasol((236, 60, 70), (250, 246, 240), (70, 200, 220)), 56, 3.6); thing("Shade1", parasol((50, 110, 220), (255, 214, 70), (250, 120, 60)), 56, 3.6)
thing("Hut", shack("SNACKS", (60, 190, 190), (226, 170, 80), (236, 60, 100)), 116, 6.4); thing("Surf", shack("SURF", (250, 200, 80), (150, 100, 60), (40, 120, 210)), 116, 6.4)
thing("Hay", hay(), 50, 2.8); thing("Mill", mill(False), 120, 9.0); thing("OldMill", mill(True), 130, 11.0)
thing("Farm", house((176, 60, 50), (96, 80, 90), (150, 190, 220)), 130, 8.5); thing("Cottage", house((236, 226, 206), (190, 90, 60), (130, 180, 214)), 130, 8.5); thing("Cabin", house((130, 82, 58), (90, 60, 60), (255, 214, 100), True), 130, 8.0)
thing("Snowman", snowman(), 40, 2.0); thing("ArrowL", arrow(False), 52, 2.4); thing("ArrowR", arrow(True), 52, 2.4)
add("Tower0", tower(1, (74, 66, 120), ((255, 226, 130), (255, 190, 90), (150, 220, 255)), 90, 190), 13); add("Tower1", tower(2, (40, 70, 110), ((150, 230, 255), (255, 240, 180)), 76, 150, "HOTEL"), 11); add("Tower2", tower(3, (110, 54, 90), ((255, 210, 120), (255, 150, 170)), 100, 120, "CLUB"), 14)
add("LampL", lamp(-1), 3.6); add("LampR", lamp(1), 3.6); add("Temple", temple(), 14)
for n in range(10): thing("Board%d" % n, board(n), 132, 7.6)
thing("Start", rs.banner(1000, "START"), 330, 15); thing("Check", rs.banner(1000, "CHECKPOINT"), 330, 15)
for n, c in enumerate(((250, 226, 170), (120, 170, 90), (240, 246, 255), (220, 220, 226))): add("Dust%d" % n, puff(c, 14, 11), 1)
for v, m in (("taxi", 1.15), ("coupe", 1.15), ("van", 1.16), ("truck", 1.16), ("wagon", 1.15)):
    for t in range(5): add(v.capitalize() + str(t), read_car("%s_%d" % (v, t)), {"truck": 4.6, "van": 3.4}.get(v, 3.3) * m, v)
for t in range(9):
    for b in range(2): add("Own%d_%d" % (t, b), read_car("own_%d_%d" % (t, b)), 3.5 * 1.32, "own")

# --- sky and horizon ------------------------------------------------------------------------------------------------
def cloud(d, x, y, w, col, seed):
    r = random.Random(seed); puffs = [(x + w * (k / 7), y - r.random() * w * .10 * math.sin(math.pi * k / 7) * 2, w * (.05 + .07 * math.sin(math.pi * k / 7)) + 2) for k in range(8)]
    for off, c in ((3, mix(col[0], col[1], 0)), (0, mix(col[0], col[1], .55)), (-2, col[1])):
        for u, v, q in puffs: q2 = q * (1 if off > 0 else .9 if off == 0 else .62); d.ellipse([u - q2 * 1.4 + (2 if off < 0 else 0), v - q2 + off, u + q2 * 1.4, v + q2 * .8 + off], fill=c)
    d.rectangle([x - 4, y + w * .05 + 3, x + w + 4, y + w * .3 + 8], fill=(0, 0, 0, 0))
def sky(stops, seed, clouds=(), col=((220, 226, 244), (255, 255, 255)), sun=None, stars=0, moon=False, strip=None):
    w, h = 492, 107; i = Image.new("RGBA", (w, h)); px = i.load()
    for y in range(h):
        t = y / (h - 1) * (len(stops) - 1)
        for x in range(w):
            q = round((t + ((x & 1) ^ (y & 1)) * .045) * 11) / 11; k = min(len(stops) - 2, int(q)); px[x, y] = mix(stops[k], stops[k + 1], min(1, q - k)) + (255,)
    r = random.Random(seed); d = ImageDraw.Draw(i)
    for _ in range(stars): x, y = r.randrange(w), r.randrange(h - 30); d.point((x, y), fill=r.choice(((255, 255, 255), (170, 180, 240), (255, 230, 170)))); r.random() < .12 and d.line([x - 1, y, x + 1, y], fill=(255, 255, 255))
    if sun: x, y, q, c, bars = sun; [d.ellipse([x - q - g, y - q - g, x + q + g, y + q + g], fill=mix(px[x, max(0, min(h - 1, y - q - g))][:3], c, f)) for g, f in ((7, .25), (3, .5), (0, 1))]; [d.rectangle([x - q, y + b, x + q, y + b + n], fill=stops[-2]) for n, b in enumerate(range(2, q, 7)) if bars]
    if moon: d.ellipse([360, 26, 392, 58], fill=(246, 242, 214)); [d.ellipse([x, y, x + s, y + s * .8], fill=(216, 210, 186)) for x, y, s in ((368, 34, 7), (380, 42, 5), (370, 47, 4), (378, 31, 4))]
    for n, (x, y, s) in enumerate(clouds):
        c = Image.new("RGBA", (w, h), (0, 0, 0, 0)); cloud(ImageDraw.Draw(c), x, y, s, col, seed * 9 + n); c.putalpha(c.getchannel("A").point(lambda a: 255 if a > 0 else 0)); i.alpha_composite(c)
    if strip: d.rectangle([0, h - 6, w, h], fill=strip); [d.line([x, y, x + 6, y], fill=mix(strip, (255, 255, 255), .5)) for x, y in ((r.randrange(w), h - 1 - r.randrange(5)) for _ in range(46))]
    return i.convert("RGB")
WHITE = ((196, 214, 240), (255, 255, 255))
SKIES = [
    sky(((34, 130, 226), (70, 170, 240), (150, 214, 248), (226, 242, 246)), 1, ((30, 62, 120), (190, 44, 90), (330, 70, 130), (120, 84, 70)), WHITE, strip=(38, 130, 206)),
    sky(((40, 110, 210), (92, 164, 236), (180, 220, 246)), 2, ((60, 50, 130), (260, 66, 110), (400, 42, 80)), WHITE, sun=(96, 24, 13, (255, 246, 190), False)),
    sky(((90, 60, 150), (226, 96, 120), (255, 160, 90), (255, 220, 140)), 3, ((60, 50, 120), (300, 38, 150)), ((200, 90, 120), (255, 190, 160)), sun=(330, 74, 24, (255, 244, 190), True)),
    sky(((8, 6, 34), (28, 14, 74), (92, 28, 120), (210, 60, 130)), 4, stars=90, moon=True),
    sky(((70, 150, 230), (140, 200, 246), (230, 240, 240)), 5, ((20, 40, 150), (220, 60, 160), (380, 36, 110), (130, 78, 90)), WHITE),
    sky(((120, 130, 190), (220, 160, 150), (250, 206, 150)), 6, ((40, 54, 140), (250, 40, 120), (370, 70, 110)), ((190, 140, 160), (255, 224, 200)), sun=(170, 64, 14, (255, 250, 220), False)),
    sky(((8, 10, 44), (30, 34, 96), (70, 74, 156), (130, 150, 216)), 7, stars=120, moon=True),
    sky(((40, 60, 130), (230, 90, 120), (255, 170, 100), (255, 226, 150)), 8, ((40, 40, 130), (210, 60, 100), (360, 46, 120)), ((210, 90, 130), (255, 196, 180)), sun=(250, 78, 28, (255, 240, 160), True)),
]
def ridge(scene, layer):
    o = []; r = random.Random(scene * 7 + layer); block = 0
    for k in range(1024):
        a = k / 1024 * 2 * math.pi; s = lambda n, p=0.0: math.sin(n * a + p); tri = lambda n, p=0.0: abs((n * k / 1024 + p) % 1 - .5) * 2
        near = layer == 1
        if scene in (0, 7): v = 13 + 9 * s(4) + 5 * s(9, 1) + 2 * s(23) if not near else 3 + 4 * s(3, 2) + 3 * s(8) + 1.5 * abs(s(70))
        elif scene == 1: v = 17 + 7 * s(3) + 4 * s(8, 1) if not near else 8 + 5 * s(5, 1) + 2 * s(12) + 1.8 * abs(s(60)) + r.random()
        elif scene == 2:                  # table mountains
            q = tri(5 if not near else 7, .2 + .1 * layer) * (1.7 + .3 * s(3)); v = min(q, 1.0) * (34 if not near else 17) - (7 if not near else 6) + 1.5 * abs(s(50))
        elif scene == 3:                  # skyline
            if block <= 0: block = r.randrange(8, 24); tall = r.randrange(16, 58) if not near else r.randrange(8, 32); gap = r.random() < .1
            block -= 1; v = 7 if gap else tall
        elif scene == 4: v = 5 + 2 * s(3) + 2 * abs(s(40)) if not near else 3 + 2 * abs(s(90)) + 2 * (s(7) > .6)
        elif scene == 5: v = 20 + 9 * s(4, 1) + 4 * s(9) if not near else 10 + 6 * s(5, 2) + 3 * abs(s(80)) + r.random() * 2
        else: v = 10 + 32 * tri(6) + 9 * tri(17, .3) + 2 * tri(41) if not near else 7 + 9 * tri(9, .2) + 4 * tri(64)
        o.append(max(0, round(v)))
    return o

# --- writing --------------------------------------------------------------------------------------------------------
groups, order = {}, []
for n, i, m, g in L: groups.setdefault(g, []).append(i); g in order or order.append(g)
def colours(pics, n):                     # the best n colours of these pictures
    v = [p[:3] for i in pics for p in i.get_flattened_data() if p[3] == 255]; k = Image.new("RGB", (len(v), 1)); k.putdata(v)
    return k.quantize(n, method=Image.Quantize.MEDIANCUT, kmeans=2, dither=Image.Dither.NONE)
def table(q, n): p = q.getpalette()[:3 * n]; p += [0] * (3 * n - len(p)); return [p[3 * k] << 16 | p[3 * k + 1] << 8 | p[3 * k + 2] for k in range(n)]
pals, pixels, tab, first = [], [], [], []
q = {g: colours(groups[g], 62) for g in order}
for g in order: pals.append([0, 0] + table(q[g], 62))
def put(i, g):
    rgb = i.convert("RGB").quantize(palette=q[g], dither=Image.Dither.NONE).get_flattened_data(); a = i.getchannel("A").get_flattened_data()
    tab.append((i.width, i.height, len(pixels), order.index(g))); pixels.extend(0 if t == 0 else 1 if t < 200 else c + 2 for c, t in zip(rgb, a))
sheet = Image.new("RGB", (1500, 1700), (104, 150, 104)); sx = sy = tall = 0
for name, img, m, g in L:
    first.append(len(tab)); put(img, g); k = img.width
    while k > 7: k = max(4, round(k * .62)); put(hard(img.resize((k, max(1, round(img.height * k / img.width))), Image.BOX), 2), g)
    if sx + img.width > 1500: sx, sy, tall = 0, sy + tall + 3, 0
    sheet.paste(img, (sx, sy), img); sx += img.width + 4; tall = max(tall, img.height)
first.append(len(tab)); sheet.crop((0, 0, 1500, min(1700, sy + tall))).save(os.path.join(os.path.dirname(out), "sheet.png"))
s2 = Image.new("RGB", (492 * 2 + 4, 111 * 4)); [s2.paste(k, (n % 2 * 496, n // 2 * 111)) for n, k in enumerate(SKIES)]; s2.save(os.path.join(os.path.dirname(out), "skies.png"))
SQ = [k.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE) for k in SKIES]
arr = lambda v, f="%d": ",".join(f % c for c in v)
def quoted(v): return '"' + "".join("\\%03o" % c for c in v) + '"'          # as text: compiles much faster than a list of numbers
with open(out, "w", newline="\n") as f:
    f.write("// made by art/road_pictures.py\n#pragma once\n#include <cstdint>\nnamespace road {\nstruct Sprite { int w, h, at, pal; };\nenum { %s, kNames };\n" % ", ".join("k" + n for n, *_ in L))
    f.write("static const Sprite kSprites[] = {%s};\nstatic const int kFirst[] = {%s};\nstatic const float kMetres[] = {%s};\n" % (",".join("{%d,%d,%d,%d}" % t for t in tab), arr(first), arr([m for _, _, m, _ in L], "%.2ff")))
    f.write("static const uint32_t kPal[][64] = {%s};\nstatic const char kPixels[] = %s;\n" % (",".join("{%s}" % arr(p) for p in pals), quoted(pixels)))
    f.write("constexpr int kSkyH = 107, kScenes = 8;\nstatic const uint32_t kSkyPal[8][256] = {%s};\nstatic const char* const kSky[8] = {\n%s };\n" % (",".join("{%s}" % arr(table(s, 256)) for s in SQ), ",\n".join(quoted(s.get_flattened_data()) for s in SQ)))
    f.write("static const uint8_t kRidge[8][2][1024] = {%s};\n} // namespace road\n" % ",".join("{%s}" % ",".join("{%s}" % arr(ridge(n, l)) for l in (0, 1)) for n in range(8)))
print("%d pictures, %d KB, skies %d KB" % (len(L), len(pixels) // 1024, 8 * 492 * 107 // 1024))
