"""The page PINBALL, table BEAT MACHINE: moving pictures and layout. The plan of the table is in pinball_table.py, the still picture and
the drawing tools in pinball_art.py, the track in pinball_beat.py.

Order of the layers: page with table, tape machine and ashtray; lamps, letters, slingshots, record, reels, meters (pieces cut out of the
page); party light; the balls on the table; bumpers and flippers; the ramps; the balls on the ramps; smoke; texts.
"""
import math

from PIL import Image, ImageChops, ImageDraw, ImageFilter

import pinball_art as A
import pinball_shelf as shelf
import pinball_table as T
from breakout_skin import film, number
from pinball_art import AMBER, BRASS, BROWN, CHROME, CREAM, GOLD, INK, OLIVE, ORANGE, WALNUT2, WINE, X0, Y0, mix
from pinball_beat import LAYERS, STYLES

# --- parameters, same order as in VintageGames.cpp
PAGE, KNOB0 = 403, 404
BEST, BALLS, SPEED, BEAT, RUN, LEARN, NOTE0 = range(420, 427)
SCORE, BALL_NO, MESSAGE, DOTS, MULT, DO0 = range(429, 435)
LAMP0, TARGET0, BUMPER0, SLING0, FLIP0, DISC = 438, 441, 445, 448, 450, 452
PLUNGER, ARROW, SAVE, TAPE, PAD0, BALL0 = 456, 457, 458, 460, 461, 464
STYLE, BEAT_VOLUME, TRACK0, MAGNET0 = 481, 482, 483, 489
VIBE0, DRUM0, LOOK0, REEL, METER0, PARTY, BONUS, SMOKE_AT = 491, 495, 497, 500, 501, 507, 508, 509
CHOICES = {BALLS: ["3 Balls", "5 Balls"], SPEED: ["Slow", "Normal", "Fast"], BEAT: ["Off", "On"], RUN: ["Off", "On"], LEARN: ["Off", "On"], STYLE: [s["name"] for s in STYLES],
           TAPE: ["0", "1", "2", "3"], PARTY: ["Off", "On"]}
SIZES, PUCK = 4, 32                     # sizes of the ball, its picture with shadow
CHOICES.update({LOOK0 + i: [str(n) for n in range(2 * SIZES + 1)] for i in range(3)})

RED = (206, 60, 44)
MSG = (460, 128)
MESSAGES = [None, (GOLD, "TAP START", "the pads belong to another game", ""), (AMBER, "HIT A PAD", "or START", ""), (GOLD, "PAUSE", "hit a pad to go on", ""),
            (ORANGE, "GAME OVER", "hit a pad for the next game", ""), (GOLD, "LEFT FLIPPERS", "hit the pad that blinks", "bottom row, first pad"),
            (GOLD, "BALL", "hit the pad that blinks", "bottom row, second pad"),
            (GOLD, "RIGHT FLIPPERS", "hit the pad that blinks", "bottom row, third pad"),
            (ORANGE, "OTHER PADS?", "tap on PADS at the right", "and choose your three pads again")]
# clap, bass, chords, lead (kick and hat play from the start)
GOALS = [("HIT THE BUMPERS", 6), ("SHOOT THE TUNNEL", 1), ("RAMP OR ORBIT", 2), ("SHOOT THE LOCK", 1)]
DOT_TEXTS = [("BEAT MACHINE", "HITS PLAY THE TUNE"), ("HOLD PAD 2", "AND LET GO"), ("TARGET", "+ 1 000"), ("B E A T", "+ 10 000"), ("LANE", "+ 1 000"),
             ("M P C", "BONUS GOES UP"), ("RAMP", "+ 5 000"), ("ORBIT", "+ 3 000"), ("TUNNEL", "+ 3 000"), ("LOCK", "+ 5 000"), ("3 BALLS!", "YOUR TRACK IS READY"),
             ("JACKPOT", "+ 25 000"), ("BALL SAVED", "GO ON"), ("BALL LOST", "ONE LAYER LESS"), ("TILT", "NO BUMPING"), ("GAME OVER", "HIT A PAD"),
             ("NEW RECORD", "GO ON!"), ("CAREFUL", "TILT!"), ("MAGNET", "BALL SAVED")]
DOT_TEXTS += [("%s!" % n, "%s NOW" % ("PLAY" if n == "CHORDS" else "PLAYS")) for n in LAYERS]
DOT_TEXTS += [("NEXT: " + n, goal if wanted == 1 else "%s  %d / %d" % (goal, k, wanted)) for n, (goal, wanted) in zip(LAYERS[2:], GOALS) for k in range(wanted)]
DOT_TEXTS += [("JACKPOTS", "RAMP ORBIT LOCK TUNNEL"), ("V I B E", "+ 2 000"), ("V I B E !", "20 S DOUBLE POINTS"), ("UP AGAIN", "THROUGH THE TUBE")]
BUMPER_FRAMES, FLIP_FRAMES, DISC_FRAMES, REEL_FRAMES, SMOKE_FRAMES = 6, 9, 24, 24, 20
BUMPER_LOOK = [("KICK", (178, 40, 34)), ("CLAP", ORANGE), ("HAT", OLIVE), ("TOM", (150, 52, 72)), ("CONGA", OLIVE)]
PADS = (1034, 18, 226, 132)             # the two lower rows of the 16 pads
PAD_AT = [(1048 + n % 4 * 51, 104 - n // 4 * 51, 45, 45) for n in range(8)]
PAD_PLACES = [(0, "LEFT", RED), (2, "RIGHT", RED), (1, "BALL", GOLD)]
BOXES = [(212, 330, "SCORE", SCORE, "fffae8c4"), (554, 330, "BEST", BEST, "fff0be5c"), (896, 110, "BALL", BALL_NO, "ffffa83c")]
# where the arrows are: x, y, direction in degrees (0 = up), and the layers (2-5, 6 = multiball) that light them
ARROWS = [(306, 324, -90, (3, 6)), (350, 366, 0, (4, 6)), (620, 360, 14, (4, 6)), (684, 262, 0, (4, 6)), (T.MID, 316, 0, (5, 6)), (T.MID, 100, 180, (2,))]


def area(x0, y0, x1, y1, up=0):
    """A rectangle of the flat table (and what stands up from it) -> rectangle on the page"""
    q = [T.tilt(x, y) for x, y in ((x0, y0), (x1, y0), (x0, y1), (x1, y1))]
    a, b = X0 + math.floor(min(p[0] for p in q)), Y0 + math.floor(min(p[1] for p in q) - up)
    return (a, b, X0 + math.ceil(max(p[0] for p in q)) - a, Y0 + math.ceil(max(p[1] for p in q)) - b)


def sling_points(side):
    return T.SLING if side == 0 else T.mirror(T.SLING)


def sling_area(side):
    q = sling_points(side)
    return area(min(p[0] for p in q) - 14, min(p[1] for p in q) - 16, max(p[0] for p in q) + 14, max(p[1] for p in q) + 14)


def flip_angle(n, f):
    _, _, down, up, _, side, _ = T.FLIPS[n]
    angle = down + (up - down) * f / (FLIP_FRAMES - 1)
    return 180 - angle if side else angle


def flip_area(n):
    (x, y), length, down, up, thick, side, _ = T.FLIPS[n]
    way, t = -1 if side else 1, thick + 5
    ends = [x - t, x + t, x + way * (length + t)]
    return area(min(ends), y + length * math.sin(math.radians(up)) - t, max(ends), y + length * math.sin(math.radians(down)) + t + 6, 5)


RECTS = {
    "lane": [area(x - 21, T.LANE_Y - 21, x + 21, T.LANE_Y + 21) for x in T.LANE_X],
    "magnet": [area(x - 20, 440, x + 20, 484) for x in (257, 2 * T.MID - 257)],
    "arrow": [area(x - 17, y - 17, x + 17, y + 17) for x, y, *_ in ARROWS],
    "target": [area(x - 22, y - 18, x + 22, y + 22) for x, y in T.TARGETS],
    "vibe": [area(x - 26, y - 23, x + 18, y + 23) for x, y in T.VIBE],
    "sling": [sling_area(n) for n in range(2)],
    "bumper": [area(x - r - 15, y - r - 15, x + r + 15, y + r + 13, 12) for x, y, r in T.BUMPERS],
    "flip": [flip_area(n) for n in range(5)],
    "label": area(T.RECORD[0] - 61, T.RECORD[1] - 61, T.RECORD[0] + 61, T.RECORD[1] + 61),
    "plunger": area(709, 480, 733, 521),
    "save": area(T.MID - 26, 498, T.MID + 26, 521),
}


def changed(plain, drawn, soft):
    """Only what differs from the page stays visible, and it fades out over the last pixels: no light ends with a hard edge"""
    r, g, b = ImageChops.difference(plain.convert("RGB"), drawn.convert("RGB")).split()
    alpha = ImageChops.lighter(ImageChops.lighter(r, g), b).point(lambda v: min(255, v * 14))
    if soft:
        w, h = drawn.size
        edge = Image.new("L", drawn.size, 0)
        d = ImageDraw.Draw(edge)
        for k in range(soft):
            d.rectangle([k, k, w - 1 - k, h - 1 - k], fill=255 * (k + 1) // (soft + 1))
        d.rectangle([soft, soft, w - 1 - soft, h - 1 - soft], fill=255)
        alpha = ImageChops.multiply(alpha, edge)
    out = drawn.copy()
    out.putalpha(alpha)
    return out


def reel_area(n):
    x, y, r = A.REELS[n][0], A.REEL_Y, A.REEL_R + 2
    q = [A.P(x + a, y + b, h) for a in (-r, r) for b in (-r, r) for h in (A.HI, A.HI + 31)]
    a, b = X0 + int(min(p[0] for p in q)), Y0 + int(min(p[1] for p in q))
    return (a, b, min(1009, X0 + math.ceil(max(p[0] for p in q))) - a, Y0 + math.ceil(max(p[1] for p in q)) - b)


def arrow(g, x, y, angle, on):
    a = math.radians(angle)
    turn = lambda px, py: (x + px * math.cos(a) - py * math.sin(a), y + px * math.sin(a) + py * math.cos(a))
    points = [turn(*p) for p in ((-9, 8), (0, -10), (9, 8), (0, 3))]
    if on:
        g.layer(lambda m: m.poly(points, 255), AMBER, 0.9, 4, True)
    g.poly(points, mix(AMBER, CREAM, 0.35) if on else mix(AMBER, WINE, 0.72))


def button(g, w, word, size, colour, ink):
    g.box(0, 0, w, 80, INK, r=13)
    g.box(1.5, 1.5, w - 3, 77, mix(colour, INK, 0.3), r=12)
    g.box(1.5, 1.5, w - 3, 71, colour, r=12)
    g.text(w / 2, 37, word, size, ink, style="Black")


def knob(n):
    return A.sprite(56, 56, lambda g: shelf.knob(g, 28, 28, 23, 135 + 270 * n / 63))


def lane(g, n, f):
    A.lamp(g, T.LANE_X[n], T.LANE_Y, 10, AMBER, f == 1, "MPC"[n])


def magnet(g, n, f):
    A.lamp(g, (257, 2 * T.MID - 257)[n], 462, 10, (240, 80, 40), f == 1, "U")


def goal(g, n, f):
    arrow(g, *ARROWS[n][:3], f - 1 in ARROWS[n][3])


def target(g, n, f):
    """0 = stands, 1 = just hit, 2 = down"""
    (x, y), up = T.TARGETS[n], f == 0
    if up:
        g.layer(lambda m: m.box(x - 9, y - 2, 26, 20, 255), INK, 0.6, 3)
    g.box(x - 13, y - (11 if up else 6), 26, 23 if up else 15, CREAM if up else (AMBER if f == 1 else (74, 58, 44)), INK, 4, 1.2)
    g.text(x, y + (0.2 if up else 1), "BEAT"[n], 20 if up else 13, WINE if up else (INK if f == 1 else (140, 116, 90)), style="Black")


def letter(g, n, f):
    """0 = dark, 1 = lit, 2 = just hit"""
    x, y = T.VIBE[n]
    if f:
        g.layer(lambda m: m.box(x - 10, y - 14, 20, 28, 255, r=5), AMBER, 0.9, 5, True)
    g.box(x - 12, y - 16, 23, 32, INK, r=5)
    g.box(x - 11 + (2 if f == 2 else 0), y - 15, 20, 30, (GOLD, CREAM)[f - 1] if f else (150, 74, 44), CREAM if f else GOLD, 4, 1.4)
    g.text(x - 1 + (2 if f == 2 else 0), y - 0.5, "VIBE"[n], 21, WINE if f else CREAM, style="Black")


def sling(g, side, f):
    tri = sling_points(side)
    (ax, ay), (bx, by) = tri[0], tri[2]
    n, way, out = math.hypot(bx - ax, by - ay), 1 if side == 0 else -1, (0, 8, 4)[f]
    mid = ((ax + bx) / 2 + way * abs(by - ay) / n * out, (ay + by) / 2 - abs(bx - ax) / n * out)
    g.layer(lambda m: m.poly([(x + 5, y + 9) for x, y in tri], 255), INK, 0.6, 4)
    if f:
        g.layer(lambda m: m.poly(tri, 255), AMBER, 0.6, 6, True)
    g.lift = 7
    g.poly(tri, (150, 40, 34) if not f else (236, 110, 50))
    g.rail([tri[2], tri[1], tri[0]], ORANGE, 5)
    g.rail([tri[0], mid, tri[2]], ORANGE if not f else GOLD, 5)
    g.lift = 0


# name: what draws number n in state f (0 = at rest, that is also in the page itself), how many, states, soft edge
PARTS = {"lane": (lane, 3, 2, 7), "magnet": (magnet, 2, 2, 7), "arrow": (goal, len(ARROWS), 8, 5), "target": (target, 4, 3, 3), "vibe": (letter, 4, 3, 5), "sling": (sling, 2, 3, 3)}


def at_rest(g):
    for draw, count, *_ in PARTS.values():
        for n in range(count):
            draw(g, n, 0)


def paint(save):
    bare, flat, big = A.still(at_rest)
    page = big.img.copy()
    g = A.Pen(page)
    shelf.shelf(g)
    for x, w, name, *_ in BOXES:
        A.slot(g, x, 540, w, 80)
        g.text(x + w / 2, 556, name, 19, GOLD, style="SemiBold")
    save(A.lit(page, (0, 0, 1280, 628)), "pi_page.png")

    for name, (draw, count, states, soft) in PARTS.items():
        for n in range(count):
            rect, looks = RECTS[name][n], {}
            plain = A.floor(flat, lambda g: None, rect)

            def group(g, f):                    # with its neighbours at rest, the pieces lie over each other
                for k in range(count):
                    if k != n:
                        draw(g, k, 0)
                draw(g, n, f)
            for f in range(states):
                key = f - 1 in ARROWS[n][3] if name == "arrow" else f
                if key not in looks:
                    looks[key] = changed(plain, A.floor(bare, lambda g: group(g, f), rect), soft) if key else Image.new("RGBA", rect[2:], (0, 0, 0, 0))
            film([looks[f - 1 in ARROWS[n][3] if name == "arrow" else f] for f in range(states)], rect[2], rect[3], save, "pi_%s%d.png" % (name, n))

    def cut(name, rect, count, draw, soft=3):
        """A film of pieces of the table; draw(pen, frame)"""
        plain = A.floor(flat, lambda g: None, rect)
        film([changed(plain, A.floor(flat, lambda g: draw(g, f), rect), soft) for f in range(count)], rect[2], rect[3], save, "pi_%s.png" % name)

    def stand(name, rect, count, draw):
        """The same for things beside the table"""
        film([A.beside(big.img, lambda g: draw(g, f), rect) for f in range(count)], rect[2], rect[3], save, "pi_%s.png" % name)

    def plunger(g, f):
        x, y = T.PLUNGER[0], 483 + f * 2.6
        for k in range(6):
            q = y + 8 + (519 - y - 8) * k / 5.5
            g.line([(x - 7, q), (x + 7, q + 2)], CHROME, 1.8)
        g.box(x - 9, y, 18, 8, (190, 44, 34), INK, 3)
    cut("plunger", RECTS["plunger"], 9, plunger)

    def save_text(g, f):
        if f:
            g.layer(lambda m: m.text(T.MID, 511, "SAVE", 14.5, 255, style="Black"), ORANGE, 0.9, 4, True)
        g.text(T.MID, 511, "SAVE", 14.5, AMBER if f else mix(WINE, INK, 0.35), style="Black")
    cut("save", RECTS["save"], 2, save_text)
    cut("label", RECTS["label"], DISC_FRAMES, lambda g, f: A.label(g, 360 * f / DISC_FRAMES))
    for n in range(2):
        stand("reel%d" % n, reel_area(n), REEL_FRAMES, lambda g, f: A.reel(g, n, 120 * f / REEL_FRAMES))
    stand("dots", A.DISPLAY, len(DOT_TEXTS), lambda g, f: A.display(g, *DOT_TEXTS[f]))
    for n in range(6):
        stand("track%d" % n, A.ROW(n), 6, lambda g, f: A.track_name(g, n, f % 3))
        stand("meter%d" % n, A.METER(n), 13, lambda g, f: A.track_meter(g, n, f))

    # --- over the balls
    for n, ((x, y, r), (name, colour)) in enumerate(zip(T.BUMPERS, BUMPER_LOOK)):
        rect = RECTS["bumper"][n]
        film([A.above(lambda g: A.bumper(g, x, y, name, colour, r, f), rect, (0, 0.6, 0.45, 0.3, 0.15, 0.05)[f]) for f in range(BUMPER_FRAMES)], rect[2], rect[3], save, "pi_bumper%d.png" % n)
    for n, ((x, y), length, _, _, thick, _, _) in enumerate(T.FLIPS):
        rect = RECTS["flip"][n]
        film([A.above(lambda g: A.flipper(g, x, y, length, flip_angle(n, f), (190, 44, 34) if n < 2 else ORANGE, thick), rect, 0.12) for f in range(FLIP_FRAMES)], rect[2], rect[3], save, "pi_flip%d.png" % n)

    def ramps(g):
        for way, colour in zip(T.RAMPS, (OLIVE, ORANGE)):
            A.ramp(g, way, colour)
    save(A.above(ramps, ramp_area()), "pi_ramps.png")
    for n in range(SIZES):
        r = T.R * (T.TILT + (1 - T.TILT) * (n + 0.5) / SIZES)
        save(A.sprite(PUCK, PUCK, lambda g: A.ball(g, PUCK / 2, PUCK / 2, r)), "pi_ball%d.png" % n)

    # the party: more light on the whole table, warmest in the middle
    glow = Image.new("L", (T.W // 2, T.H // 2), 0)
    m = A.Pen(glow)
    keep, A.Z = A.Z, 1
    m.x = m.y = 0
    m.poly([(180, 30), (320, 30), (344, 240), (136, 240)], 60)
    m.oval(235, 120, 75, 95, 90)
    A.Z = keep
    glow = glow.filter(ImageFilter.GaussianBlur(26)).resize((T.W, T.H), Image.BICUBIC)
    warm = Image.new("RGBA", glow.size, (255, 176, 70, 0))
    warm.putalpha(glow.point(lambda v: v * 2 // 5))
    save(warm, "pi_party.png")
    rect = SMOKE
    light = A.LIGHT.crop((rect[0], rect[1], rect[0] + rect[2], rect[1] + rect[3]))

    def smoke(f):
        pics = []
        for c in ((0, 0, 0), (255, 255, 255)):
            g = A.Pen(Image.new("RGB", (rect[2] * A.Z, rect[3] * A.Z), c), X0 - rect[0], Y0 - rect[1])
            A.smoke(g, f / SMOKE_FRAMES)
            pics.append(g.img.resize(rect[2:], Image.LANCZOS))
        return A.transparent(*pics, light)
    film([smoke(f) for f in range(SMOKE_FRAMES)], rect[2], rect[3], save, "pi_smoke.png")

    # --- texts and controls
    def message(m):
        def draw(g):
            g.box(1, 1, MSG[0] - 3, MSG[1] - 3, (40, 20, 16), m[0], 16, 3)
            two = bool(m[3])
            g.text(MSG[0] / 2, 36 if two else 46, m[1], 40 if two else 48, m[0], style="Black")
            g.text(MSG[0] / 2, 76 if two else 94, m[2], 23, CREAM, style="SemiBold")
            if two:
                g.text(MSG[0] / 2, 102, m[3], 20, GOLD, style="SemiBold")
        return A.sprite(*MSG, draw)
    film([m and message(m) for m in MESSAGES], *MSG, save, "pi_message.png")

    def bonus(n):
        colour = ((236, 120, 60) if n % 4 else CREAM) if n < 4 else AMBER
        return A.sprite(200, 46, lambda g: g.text(100, 21, "%dx" % ((1, 2, 4, 6)[n % 4] * (1 + n // 4)), 42, colour, style="Black"))
    film([bonus(n) for n in range(8)], 200, 46, save, "pi_bonus.png")
    for n, (_, name, colour) in enumerate(PAD_PLACES):
        def pad(f):
            c = (mix(colour, INK, 0.55), colour, mix(colour, (255, 255, 255), 0.6))[f]

            def draw(g):
                g.box(0.5, 0.5, 44, 44, c, mix(c, CREAM, 0.4), 7, 2)
                g.text(22.5, 22, name, 14, CREAM if f == 0 or (f == 1 and n < 2) else INK, style="Black")
            return A.sprite(45, 45, draw)
        film([pad(f) for f in range(3)], 45, 45, save, "pi_pad%d.png" % n)
    save(Image.new("RGBA", PADS[2:], (0, 0, 0, 0)), "pi_learn_off.png")
    save(A.sprite(*PADS[2:], lambda g: g.box(1, 1, PADS[2] - 3, PADS[3] - 3, None, AMBER, 11, 4)), "pi_learn_on.png")
    film([knob(n) for n in range(64)], 56, 56, save, "pi_ring.png")
    for name, word, colour in (("start", "START", (150, 160, 70)), ("pause", "PAUSE", GOLD)):
        save(A.sprite(112, 80, lambda g: button(g, 112, word, 28, colour, INK)), "pi_%s.png" % name)
    save(A.sprite(72, 80, lambda g: button(g, 72, "MENU", 21, (150, 60, 36), CREAM)), "pi_back.png")


SLOT = (244, 66)                        # a compartment of the wall unit
SMOKE = (806, 60, 126, 400)


def ramp_area():
    q = [p for way in T.RAMPS[:2] for p in way]
    return area(min(p[0] for p in q) - 26, min(p[1] for p in q) - 24, max(p[0] for p in q) + 26, max(p[1] for p in q) + 24)


def slots(k):
    """The controls of the wall unit; the hi-fi unit with its name is part of the page (pinball_shelf.py)"""
    out = []
    for key, over in (("slot", "menu overlay"), ("knob", "knob overlay")):
        value = k.label("value", "Value", 21, "ffffb04a", (66, 27, 102, 28))
        value["componentData"]["data"]["textStyle"]["justification"] = "horizontallyCentred verticallyCentred"
        value["componentData"]["data"]["textStyle"]["font"]["style"] = "Bold"
        out.append({"key": "pi " + key, "value": k.component([
            k.entry("focus", "Focus", {"version": 1, "backgroundColour": "19ffffff", "outlineColour": "ffffa83c",
                                       "backgroundInset": 2.0, "outlineThickness": 2.0}, (0, 0, *SLOT), when="WhenFocussed"),
            k.entry("ring", "Knob", {"version": 3, "knobType": "FilmStrip", "filmStrip": "pi_ring.png", "numFrames": 64,
                                     "invert": False, "dragOrientation": "Vertical", "handleName": "Data"}, (10, 5, 56, 56)), value],
            [k.action("Mouse Down", "Q-Link"), k.action("Double Click", "Show Overlay", over), k.action("Enter Pressed", "Show Overlay", over)])})
    return out


def layout(k):
    def only(entry, value, count, param):
        entry["bounds"]["version"] = 2
        entry["bounds"]["additionalInvalidatingHandles"] = ["IndexedEnabling/%d/%d/Parameter %d" % (value, count, param)]
        return entry

    def balls(above):
        for i in range(3):
            for n in range(SIZES):
                e.append(only(k.entry("ball", "XYPad", {"version": 1, "xPositionHandle": "Parameter %d" % (BALL0 + 2 * i), "yPositionHandle": "Parameter %d" % (BALL0 + 2 * i + 1),
                                                        "image": "pi_ball%d.png" % n}, (X0, Y0, T.W, T.H)), 1 + n + (SIZES if above else 0), 2 * SIZES + 1, LOOK0 + i))

    e = [k.picture("page", "pi_page.png", (0, 0, 1280, 628))]
    e.append(k.film("save", "pi_save.png", 2, SAVE, RECTS["save"]))
    e.append(k.film("record", "pi_label.png", DISC_FRAMES, DISC, RECTS["label"]))
    e.append(k.film("plunger", "pi_plunger.png", 9, PLUNGER, RECTS["plunger"]))
    for name, param, frames in (("arrow", None, 8), ("magnet", MAGNET0, 2), ("lane", LAMP0, 2), ("target", TARGET0, 3), ("vibe", VIBE0, 3), ("sling", SLING0, 3)):
        for n, rect in enumerate(RECTS[name]):
            e.append(k.film(name, "pi_%s%d.png" % (name, n), frames, ARROW if param is None else param + n, rect))
    e.append(only(k.picture("party", "pi_party.png", (X0, Y0, T.W, T.H)), 1, 2, PARTY))
    balls(False)
    for n, rect in enumerate(RECTS["bumper"]):
        e.append(k.film("bumper", "pi_bumper%d.png" % n, BUMPER_FRAMES, BUMPER0 + n if n < 3 else DRUM0 + n - 3, rect))
    for n, rect in enumerate(RECTS["flip"]):
        e.append(k.film("flipper", "pi_flip%d.png" % n, FLIP_FRAMES, FLIP0 + T.FLIPS[n][5], rect))
    e.append(k.picture("ramps", "pi_ramps.png", ramp_area()))
    balls(True)
    for n in range(2):
        e.append(k.film("reel", "pi_reel%d.png" % n, REEL_FRAMES, REEL, reel_area(n)))
    e.append(k.film("display", "pi_dots.png", len(DOT_TEXTS), DOTS, A.DISPLAY))
    for n in range(6):
        e.append(k.film("track", "pi_track%d.png" % n, 6, TRACK0 + n, A.ROW(n)))
        e.append(k.film("meter", "pi_meter%d.png" % n, 13, METER0 + n, A.METER(n)))
    e.append(k.film("smoke", "pi_smoke.png", SMOKE_FRAMES, SMOKE_AT, SMOKE))
    for n, (place, *_) in enumerate(PAD_PLACES):
        e.append(k.film("pad", "pi_pad%d.png" % n, 3, PAD0 + n, PAD_AT[place]))
    e.append(k.film("message", "pi_message.png", len(MESSAGES), MESSAGE, (X0 + T.MID - MSG[0] // 2, Y0 + 290, *MSG)))
    for name, on, off, param, rect in (("learn", "pi_learn_on.png", "pi_learn_off.png", LEARN, PADS), ("start", "pi_pause.png", "pi_start.png", RUN, (88, 540, 112, 80)),
                                       ("menu", "pi_back.png", "pi_back.png", PAGE, (10, 540, 72, 80))):
        e.append(k.entry(name, "Button", {"version": 2, "onImage": on, "offImage": off, "buttonId": 0 if name == "menu" else 1, "numButtonsInGroup": 7 if name == "menu" else 1,
                                          "handleName": "Data", "gestureBehaviour": "Instant"}, rect, param, focus="Yes"))
    for x, w, name, param, colour in BOXES:
        e.append(number(k, name.lower(), param, 44, colour, (x + 2, 566, w - 4, 52)))
    e.append(k.film("bonus", "pi_bonus.png", 8, BONUS, (1041, 565, 200, 46)))
    data = {"version": 1, "handleName": "Data"}
    for i, p in enumerate((k.VOLUME, BEAT_VOLUME, STYLE, SPEED, BALLS)):
        e.append(k.entry("slot", "pi slot" if i > 1 else "pi knob", data, (shelf.IN0, shelf.BOARDS[1 + i] + shelf.THICK, *SLOT), p, focus="Yes"))
    return e
