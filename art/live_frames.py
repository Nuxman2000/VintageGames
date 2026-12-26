"""What surrounds the live games: a spaceship (Break Beat Box), the same ship in red and blue (Duo), a factory (Beat Belt), a wall unit of the seventies
(Pinball) and a cockpit (Astro Slay). Called by live_skin.py.

The ships, the factory and the cockpit are calculated by live_panels.cpp (panels_render.py puts them into art/devices/live_*.png), the wall unit is drawn
here with pinball_art.py and pinball_shelf.py. This file writes the words on them and cuts out the knobs and keys. Nothing here moves while you play: a
picture that changes would make the MPC paint over the live game.
"""
import math
import random

from PIL import Image, ImageDraw

import breakout_draft
import device_skin as D
import pinball_art as A
import pinball_shelf as S
from device_skin import AMBER, FRAMES, ICE, PALE, SHIP_INK, WHITE, Z, Pen
from pinball_art import CREAM, GOLD, INK, OLIVE, ORANGE, RUST, WALNUT

breakout_draft.FONTS = A.FONTS = D.FONTS
SCENES = {2: "break", 5: "duo", 4: "belt", 7: "astro"}                  # page of the plugin: picture
BY, BH = 542, 78
KEYS = {"menu": (10, 72), "start": (88, 112), "help": (890, 122), "music": (1026, 118), "learn": (1154, 118), "wide": (1026, 246)}      # x and width, as in live_panels.cpp
ASK = {"qlink": (1048, 386, 202, 56), "pads": (1048, 452, 202, 56)}     # Beat Belt: what moves the sled
LCD, IRON, SIGNAL, RED, BLUE = (24, 40, 34), (38, 36, 34), (90, 255, 150), (255, 84, 72), (84, 170, 255)
PIN = [(1028, S.BOARDS[0] + 22), (1028, 122)]                           # Pinball: the hi-fi units with the knobs
FLOORS = (2, 100, 198, 296, 528)                                        # the boards of its wall unit

D.both("live ship", (246, 104), "lv_knob_ship.png", FRAMES, (4, 4, 96, 96), (108, 50, 122, 34), 22, ICE)
D.both("live belt", (246, 104), "lv_knob_belt.png", FRAMES, (16, 18, 72, 72), (108, 50, 122, 34), 22, LCD)
D.both("live astro", (246, 104), "lv_knob_astro.png", FRAMES, (22, 22, 60, 60), (108, 50, 122, 34), 22, AMBER)
D.both("live pin", (176, 76), "lv_knob_pin.png", FRAMES, (8, 8, 56, 56), (66, 28, 100, 32), 22, A.AMBER)
CONTROL = {2: "live ship", 5: "live ship", 4: "live belt", 7: "live astro", 6: "live pin"}


def place(n, i):
    """Where the control number i (volume, speed, players or style) of page n stands"""
    return PIN[i] if n == 6 else (1026, 8 + 110 * i)


# --------------------------------------------------------------------------------------------------- words on the calculated pictures
def shine(p, x, y, s, size, c, blur=5):
    p.shine(lambda d: d.text((x * Z, y * Z), s, font=p.font(size, "Black"), fill=c, anchor="mm"), blur, 2)


def names(p, words, ink, ring=False):
    for i, name in enumerate(words):
        p.text(1131, 37 + 110 * i, name, 21, ink, "lm", "Black")
        if ring:
            D.dark_lamps(p, 1078, 60 + 110 * i, 38, 19)


def dial(p, x, y, r, c):
    p.d.ellipse([(x - r) * Z, (y - r) * Z, (x + r) * Z, (y + r) * Z], outline=c, width=int(r * .18 * Z))
    p.d.line([(x * Z, y * Z), ((x + r * .6) * Z, (y - r * .6) * Z)], fill=c, width=int(r * .18 * Z))


def links(p, bottom, c, dim):
    """The column of the four Q-Links: what the top and the bottom one do"""
    for i in range(4):
        word = {0: "VOLUME", 3: bottom}.get(i)
        dial(p, 1066, 378 + 37 * i, 13, c if word else dim)
        if word:
            p.text(1090, 378 + 37 * i, word, 20, c, "lm", "Black")
    p.text(1090, 433, "Q-LINKS", 15, dim, "lm")


def stars(p, cx, cy, r):
    """A window of the ship with a planet"""
    rnd, sky = random.Random(4), Image.new("RGB", p.img.size)
    d = ImageDraw.Draw(sky)
    dot = lambda x, y, s, c: d.ellipse([(x - s) * Z, (y - s) * Z, (x + s) * Z, (y + s) * Z], fill=c)
    for y in range(-r, r):
        d.line([((cx - r) * Z, (cy + y) * Z), ((cx + r) * Z, (cy + y) * Z)], fill=(8, 10 + (y + r) // 5, 40 + (y + r) // 2), width=Z)
    for _ in range(26):
        dot(cx + rnd.uniform(-r, r), cy + rnd.uniform(-r, r), rnd.uniform(.5, 1.2), WHITE)
    for k in range(17):
        d.ellipse([(cx - 9 + k * .45) * Z, (cy - 9 + k * .45) * Z, (cx + 25 - k * 1.2) * Z, (cy + 25 - k * 1.2) * Z], fill=(150 + 6 * k, 60 + 7 * k, 60 + 3 * k))
    d.arc([(cx - 20) * Z, (cy + 1) * Z, (cx + 36) * Z, (cy + 15) * Z], 20, 200, fill=(255, 214, 150), width=2 * Z)
    m = Image.new("L", p.img.size, 0)
    ImageDraw.Draw(m).ellipse([(cx - r) * Z, (cy - r) * Z, (cx + r) * Z, (cy + r) * Z], fill=255)
    p.img.paste(sky, (0, 0), m)
    p.d = ImageDraw.Draw(p.img)


def ship(p):
    names(p, ("VOLUME", "SPEED"), SHIP_INK, True)
    stars(p, 1088, 280, 33)
    links(p, "PADDLE", ICE, (60, 84, 104))
    shine(p, 546, 580, "BREAK BEAT BOX", 40, ICE)


def duo(p):
    dim = (60, 84, 104)
    names(p, ("VOLUME", "SPEED", "PLAYERS"), SHIP_INK, True)
    for x, title, words in ((1050, "1 PLAYER", {0: ("VOLUME", ICE), 3: ("RED", RED)}), (1160, "2 PLAYERS", {0: ("RED", RED), 3: ("BLUE", BLUE)})):
        p.text(x - 8, 372, title, 17, PALE, "lm", "Black")
        for i in range(4):
            word, c = words.get(i, ("", dim))
            dial(p, x, 398 + 25 * i, 9, c)
            p.text(x + 16, 398 + 25 * i, word, 16, c, "lm", "Black")
    p.text(1149, 496, "Q-LINKS", 14, dim)
    p.d.line([(1144 * Z, 366 * Z), (1144 * Z, 480 * Z)], fill=dim, width=Z)
    shine(p, 455, 580, "BREAK BEAT BOX", 36, RED)
    shine(p, 694, 580, "DUO", 40, BLUE)


def belt(p):
    names(p, ("VOLUME", "SPEED", "STYLE"), IRON)
    for i in range(3):
        for q in range(11):
            a = math.radians(135 + 27 * q)
            p.d.line([((1078 + r * math.cos(a)) * Z, (62 + 110 * i + r * math.sin(a)) * Z) for r in (36, 41)], fill=IRON, width=int(1.5 * Z))
    p.text(1149, 364, "MOVE THE SLED BY", 21, IRON, style="Black")
    p.text(546, 581, "BEAT BELT", 46, IRON, style="Black")


def astro(p):
    names(p, ("VOLUME", "SPEED"), PALE)
    cx, cy, net = 1086, 280, (30, 110, 66)                              # the radar
    for r in (12, 24, 36):
        p.d.ellipse([(cx - r) * Z, (cy - r) * Z, (cx + r) * Z, (cy + r) * Z], outline=net, width=Z)
    p.d.line([((cx - 36) * Z, cy * Z), ((cx + 36) * Z, cy * Z)], fill=net, width=Z)
    p.d.line([(cx * Z, (cy - 36) * Z), (cx * Z, (cy + 36) * Z)], fill=net, width=Z)
    p.shine(lambda d: d.pieslice([(cx - 36) * Z, (cy - 36) * Z, (cx + 36) * Z, (cy + 36) * Z], 285, 318, fill=(20, 110, 60)), 2)
    p.shine(lambda d: [d.ellipse([(cx + a - 2.5) * Z, (cy + b - 2.5) * Z, (cx + a + 2.5) * Z, (cy + b + 2.5) * Z], fill=SIGNAL) for a, b in ((16, -22), (-14, -12), (22, 8))], 2, 2)
    links(p, "STEER", AMBER, (110, 84, 44))
    shine(p, 546, 580, "ASTRO SLAY", 44, (255, 150, 50))
    for x, v in ((252, .7), (840, .35)):
        for q in range(9):
            a = math.radians(150 + 30 * q)
            p.d.line([((x + r * math.cos(a)) * Z, (581 + r * math.sin(a)) * Z) for r in (14, 18)], fill=(255, 80, 60) if q > 6 else PALE, width=int(1.3 * Z))
        a = math.radians(150 + 240 * v)
        p.d.line([(x * Z, 581 * Z), ((x + 15 * math.cos(a)) * Z, (581 + 15 * math.sin(a)) * Z)], fill=(255, 120, 40), width=2 * Z)


# ink of the keys: menu, start, help, then music and learn when they are lit and when they are dark
INKS = {2: (WHITE, WHITE, WHITE, (10, 40, 60), PALE), 5: (WHITE, WHITE, WHITE, (10, 40, 60), PALE), 7: (WHITE, WHITE, WHITE, (50, 24, 6), WHITE),
        4: ((250, 244, 230), (250, 250, 236), (250, 244, 230), (250, 250, 236), (250, 244, 230))}
LINES = {("menu", 0): ["MENU"], ("menu", 1): ["MENU"], ("start", 0): ["START"], ("start", 1): ["PAUSE"], ("help", 0): ["HOW TO", "PLAY"], ("help", 1): ["HOW TO", "PLAY"],
         ("music", 0): ["MUSIC", "OFF"], ("music", 1): ["MUSIC", "ON"], ("wide", 0): ["MUSIC OFF"], ("wide", 1): ["MUSIC ON"], ("learn", 0): ["LEARN", "PADS"], ("learn", 1): ["HIT THE", "PADS"]}
SIZE = {"menu": 18, "start": 27, "help": 18, "music": 19, "wide": 26, "learn": 19}


def keys_of(n):
    return ("menu", "start", "help", "wide") if n in (2, 5) else ("menu", "start", "help", "music", "learn")


def key_picture(src, key, n, on):
    x, w = KEYS[key]
    p = Pen(src.crop((x, 0, x + w, BH)))
    lit = INKS[n][{"menu": 0, "start": 1, "help": 2}.get(key, 3 if on else 4)]
    if n == 4 and key == "learn" or n == 4 and key == "start" and on:   # bright keys
        lit = IRON
    lines = LINES[key, on]
    for i, s in enumerate(lines):
        p.text(w / 2, 38.5 + (i - (len(lines) - 1) / 2) * 20, s, 15.5 if key == "menu" and n in (2, 5) else SIZE[key], lit, style="Black")
    return p.done()


def calculated(save, n):
    name = SCENES[n]
    p = Pen(D.picture("live_" + name))
    {2: ship, 5: duo, 4: belt, 7: astro}[n](p)
    save(p.done(), "lv_page%d.png" % n)
    dark, lit = D.picture("live_" + name).crop((0, BY, 1280, BY + BH)), D.picture("live_%s_on" % name)
    for key in keys_of(n):
        for on in (0, 1):                                               # START is on the picture with the lit keys, PAUSE on the other one
            save(key_picture(lit if (not on if key == "start" else on) else dark, key, n, on), "lv_%s%d_%s.png" % (key, n, "on" if on else "off"))


# --------------------------------------------------------------------------------------------------- the wall unit of the seventies
def wall():
    g, mix = A.Pen(), A.mix
    light = mix(WALNUT, (190, 120, 70), .3)
    edge, below = (206, 146, 94), S.IN1 - S.IN0
    A.wood(g, 0, 0, 1280, 628, mix(WALNUT, INK, .35), 5)
    A.wood(g, S.X, 0, S.WIDE, 540, mix(WALNUT, INK, .62), 51, True)
    for y in FLOORS[:-1]:
        S.shade(g, lambda m, y=y: m.box(S.IN0, y + 9, below, 13, 255), .75, 5)
    for x in (S.X, S.IN1):
        A.wood(g, x, 0, 10, 540, mix(WALNUT, (190, 120, 70), .25), 60 + x, True)
        g.box(x, 0, 10, 540, None, INK, 0, 1.4)
    for i, y in enumerate(FLOORS):
        A.wood(g, S.IN0, y, below, 9, light, 70 + i)
        g.box(S.IN0, y, below, 9, None, INK, 0, 1.4)
        g.line([(S.IN0 + 1, y + 2), (S.IN1 - 1, y + 2)], edge, 1)
    for i, name in enumerate(("VOLUME", "SPEED")):
        S.unit(g, FLOORS[i] + 22, FLOORS[i + 1], name, i == 0)
    S.books(g, 1206, FLOORS[1], 3, 1256)
    S.lava(g, 1222, FLOORS[2])
    S.cactus(g, 1253, FLOORS[2])
    base = FLOORS[3]
    S.records(g, 1036, base)
    S.globe(g, 1122, base)
    S.mushroom(g, 1182, base)
    S.books(g, 1212, base, 9, 1262)
    # the drum machine: which pads, which Q-Link
    S.shade(g, lambda m: m.box(1038, 326, 226, 204, 255), .7, 5)
    A.wood(g, 1034, 322, 226, 206, WALNUT, 81)
    g.box(1034, 322, 226, 206, None, INK, 4, 1.6)
    g.box(1041, 328, 212, 194, (206, 194, 170), INK, 3, 1.4)
    g.text(1050, 344, "YOUR PADS", 19, INK, "lm", "Black")
    for k, c in enumerate((RUST, ORANGE, GOLD, OLIVE)):
        g.box(1160, 337 + 3.6 * k, 84, 3.6, c)
    for n in range(8):
        x, y = 1048 + n % 4 * 51, 410 - n // 4 * 51
        S.solid(g, x, y, 45, 45, {0: RUST, 1: GOLD, 2: RUST}.get(n, (84, 58, 46)), 5)
        if n < 3:
            g.text(x + 22.5, y + 23, ("LEFT", "BALL", "RIGHT")[n], 13.5, INK if n == 1 else CREAM, style="Black")
    S.knob(g, 1068, 488, 19, 315)
    g.text(1096, 480, "TOP Q-LINK", 16, INK, "lm", "Black")
    g.text(1096, 498, "VOLUME", 16, RUST, "lm", "Black")
    S.leaves(g)
    # the shelf below the table, on it a radio with the name
    A.wood(g, 0, 531, 1280, 9, light, 91)
    g.box(0, 531, 1280, 9, None, INK, 0, 1.4)
    g.line([(0, 533.5), (1280, 533.5)], edge, 1)
    S.shade(g, lambda m: m.box(0, 540, 1280, 12, 255), .7, 5)
    S.shade(g, lambda m: m.box(216, 548, 668, 74, 255), .7, 5)
    A.wood(g, 212, 544, 668, 76, WALNUT, 33)
    g.box(212, 544, 668, 76, None, INK, 6, 1.6)
    for x0 in (222, 762):
        g.box(x0, 552, 108, 60, (120, 96, 62), INK, 4, 1.4)
        for q in range(0, 104, 4):
            g.line([(x0 + 3 + q, 555), (x0 + 3 + q, 609)], (74, 54, 36), 1.3)
    g.box(340, 552, 412, 60, (40, 20, 12), INK, 5, 1.6)
    g.layer(lambda m: m.box(344, 556, 404, 52, 255, r=4), (255, 140, 50), .28, 4, add=True)
    g.layer(lambda m: m.text(546, 580, "PINBALL", 44, 255, style="Black"), ORANGE, .8, 5, add=True)
    g.text(546, 580, "PINBALL", 44, (255, 206, 120), style="Black")
    for k, c in enumerate((RUST, ORANGE, GOLD, OLIVE)):
        g.box(354, 572 + 4.4 * k, 90, 4.4, c)
        g.box(648, 572 + 4.4 * k, 90, 4.4, c)
    return g


def wood_key(g, key, on):
    x, w = KEYS[key]
    brown = (84, 58, 46)
    c, ink = {("menu", on): (RUST, CREAM), ("start", 0): (OLIVE, CREAM), ("start", 1): (GOLD, INK), ("help", on): ((52, 104, 100), CREAM),
              ("music", 1): (ORANGE, INK), ("learn", 1): (GOLD, INK)}.get((key, on), (brown, CREAM))
    S.shade(g, lambda m: m.box(x + 2, 550, w + 2, 72, 255), .7, 4)
    g.box(x, 545, w, 75, A.mix(c, INK, .5), INK, 9, 1.6)
    g.box(x + 1.5, 546, w - 3, 67, c, None, 8)
    g.layer(lambda m: m.box(x + 6, 548, w - 12, 5, 255, r=2), (255, 244, 220), .5, 1)
    lines = LINES[key, on]
    for i, s in enumerate(lines):
        g.text(x + w / 2, 579 + (i - (len(lines) - 1) / 2) * 20, s, SIZE[key], ink, style="Black")


def seventies(save):
    g, whole = wall(), (0, 0, 1280, 628)
    bare = g.img.copy()
    for on in (0, 1):
        q = A.Pen(bare.copy())
        for key in keys_of(6):
            wood_key(q, key, on)
        page = A.lit(q.img, whole)
        for key in keys_of(6):
            x, w = KEYS[key]
            save(page.crop((x, BY, x + w, BY + BH)), "lv_%s6_%s.png" % (key, "on" if on else "off"))
        if not on:
            ImageDraw.Draw(page).rounded_rectangle([14, 1, 1022, 533], 5, fill=(24, 12, 10), outline=(196, 128, 62), width=2)
            save(page, "lv_page6.png")
    D.film([A.sprite(56, 56, lambda q: S.knob(q, 28, 28, 23, 135 + 270 * i / (FRAMES - 1))) for i in range(FRAMES)], save, "lv_knob_pin.png")


# ---------------------------------------------------------------------------------------------------
def paint(save):
    for n in SCENES:
        calculated(save, n)
    seventies(save)
    ask = {0: D.picture("live_belt").crop((1048, 386, 1250, 508)), 1: D.picture("live_belt_ask")}
    for i, (key, word) in enumerate((("qlink", "Q-LINK"), ("pads", "PADS"))):
        for on in (0, 1):
            p = Pen(ask[on].crop((0, 66 * i, 202, 66 * i + 56)))
            p.text(101, 27, word, 25, IRON if on else (226, 220, 206), style="Black")
            save(p.done(), "lv_%s_%s.png" % (key, "on" if on else "off"))
    frames = []
    for i, turning in enumerate(D.disc("live_knob_break", 30.5)):
        f = D.lamps(96, 38, 19, i / (FRAMES - 1))
        f.alpha_composite(turning, (16, 16))
        frames.append(f)
    D.film(frames, save, "lv_knob_ship.png")
    D.film(D.disc("live_knob_belt", 33.5), save, "lv_knob_belt.png")
    D.film(D.disc("live_knob_astro", 28), save, "lv_knob_astro.png")
