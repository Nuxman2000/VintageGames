"""The page BREAK BEAT BOX: pictures and layout. Called by make_skin.py; the drawing tools come from breakout_draft.py.

The numbers must match src/VintageGames.cpp and src/breakout_game.h.
"""
import random

from PIL import Image, ImageDraw

from breakout_draft import (BH, BW, BX, COLS, EDGE, FH, FW, FX, FY, RAINBOW, ROWS, S, THEMES,
                            font, glow, mix, pill, sc, text)
import breakout_extras as extras
import device_skin as device

T = THEMES["A"]
GAME = 59                               # first parameter of this page
BEST, PADDLE, SPEED, EFFECTS, RUN, SCORE, LEVEL, LIVES, MESSAGE, PAD, SIZE, GLUE, EXTRA, TIME = range(GAME + 1, GAME + 15)
BALL0 = GAME + 15
DOT0 = BALL0 + 6
CAP0 = DOT0 + 10
CELL0 = CAP0 + 12
FIELD = 835                             # since 3.5.0: background, laser on, extra shown, falling extra, beams
LASER, SHOWN, CAP_LASER, SHOT0 = FIELD + 1, FIELD + 2, FIELD + 3, FIELD + 5
SHOTS, SHOT = 3, (44, 20)
CHOICES = {GAME: ["Scope Tennis", "Break Beat Box", "Coast Run", "Beat Belt", "Break Beat Box Duo", "Pinball"], SPEED: ["Slow", "Normal", "Fast", "Turbo"], EFFECTS: ["Off", "On"],
           RUN: ["Off", "On"], SIZE: ["Normal", "Big"], GLUE: ["Off", "On"]}
CHOICES.update({FIELD: ["Level %d" % n for n in range(1, 9)], LASER: ["Off", "On"]})
CHOICES.update({SHOT0 + 5 * i + 3 + k: ["Off", "On"] for i in range(SHOTS) for k in range(2)})
PUCK_W = 1100                           # the XY pads reach below the controls at the right (parking place)
FACE, PAD_W, HEIGHTS = 942, 26, (116, 186)
FRAMES, PIECES, PIECE = 123, 8, 62
INNER = FH - 2 * EDGE
MSG = (400, 120)
MESSAGES = [None, ("HIT ANY PAD", "to start"), ("PAUSE", "hit any pad"), ("NEXT BALL", "hit any pad"),
            ("LEVEL CLEAR!", "well done"), ("GAME OVER", "hit any pad to play again"), ("TAP START", "or move the paddle")]
TIME_STEPS = 32
LIVES_W = 184
# Covers for the parked pucks, cut so that they fit the Q-Link rectangles
SIDE = [(1010, 0, 9, 535), (1019, 3, 256, 444), (1019, 447, 256, 88)]


def small(img, w, h):
    return img.resize((w, h), Image.LANCZOS)


def sprite(w, h, draw):
    """Draws large on black and white and works out the transparency from the difference: soft edges stay clean."""
    a, b = (Image.new("RGB", (w * S, h * S), c) for c in ((0, 0, 0), (255, 255, 255)))
    draw(a)
    draw(b)
    a, b = small(a, w, h), small(b, w, h)
    out = Image.new("RGBA", (w, h))
    pa, pb, po = a.load(), b.load(), out.load()
    for y in range(h):
        for x in range(w):
            alpha = max(0, min(255, 255 - max(pb[x, y][i] - pa[x, y][i] for i in range(3))))
            if alpha:
                po[x, y] = tuple(min(255, pa[x, y][i] * 255 // alpha) for i in range(3)) + (alpha,)
    return out


def film(frames, w, h, save, name):
    assert h * len(frames) <= 8192, name
    img = Image.new("RGBA", (w, h * len(frames)), (0, 0, 0, 0))
    for i, f in enumerate(frames):
        if f is not None:
            img.paste(f, (0, i * h))
    save(img, name)


def paddle(h):
    def draw(img):
        pill(img, 0, 0, PAD_W, h, (255, 70, 60), 12)
        pill(img, 0, 24, PAD_W, h - 48, (205, 216, 236), 3)
        pill(img, 7, 40, PAD_W - 14, h - 80, T["accent"], 5)
    return sprite(PAD_W, h, draw)


def block(i):
    """Frames of a cell: nothing, 8 colours, silver, cracked silver, gold, two pictures of the burst."""
    if i == 0:
        return None
    colour = RAINBOW[i - 1] if i <= 8 else {9: (186, 200, 220), 10: (150, 160, 180), 11: (255, 196, 40)}.get(i)

    def draw(img):
        d = ImageDraw.Draw(img)
        if i >= 12:
            rnd = random.Random(i)
            if i == 12:
                pill(img, 5, 7, BW - 10, BH - 14, (255, 255, 255), 8)
            for _ in range(16 if i == 12 else 12):
                x, y, s = rnd.random() * (BW - 6), rnd.random() * (BH - 6), 3 + rnd.random() * (3 if i == 12 else 1.5)
                d.rectangle(sc(x, y, x + s, y + s), fill=rnd.choice(RAINBOW))
            return
        pill(img, 1, 1, BW - 2, BH - 2, colour, 7)
        if i >= 9:
            d.rounded_rectangle(sc(9, 12, BW - 9, BH - 12), 3 * S, outline=mix(colour, (255, 255, 255), 0.7), width=2 * S)
        if i == 10:
            d.line(sc(12, 4, 20, 18, 14, 27, 25, 45), fill=(50, 56, 76), width=3 * S)
            d.line(sc(20, 18, 32, 22), fill=(50, 56, 76), width=2 * S)
    return sprite(BW, BH, draw)


def paint(save):
    # the spaceship; the background of level 1 is part of the page, the others lie on it
    p = device.page("ship")
    for n in range(7, -1, -1):
        p.img.paste(extras.field(n).crop(sc(EDGE, EDGE, FW, FH - EDGE)), sc(FX + EDGE, FY + EDGE))
        glow(p.img, (FX + FW - 5, FY + 20, FX + FW, FY + FH - 20), (255, 40, 60), 6, 0.9, "rectangle")
        page = p.done().convert("RGBA")
        if n:
            save(page.crop((FX + EDGE, FY + EDGE, FX + FW, FY + FH - EDGE)), "bo_field%d.png" % n)
    ship = device.page("ship").done().convert("RGBA")
    page.paste(ship.crop((FX + FW, 0, 1280, 628)), (FX + FW, 0))
    save(page, "bo_page.png")
    for i, (x, y, w, h) in enumerate(SIDE):     # what hides the parked pucks
        save(ship.crop((x, y, x + w, y + h)), "bo_side%d.png" % i)

    # pucks
    save(sprite(26, 26, lambda i: pill(i, 2, 2, 22, 22, (235, 242, 255), gloss=False)), "bo_ball.png")
    dot = Image.new("RGBA", (14 * S, 14 * S), (0, 0, 0, 0))
    ImageDraw.Draw(dot).ellipse(sc(1, 1, 13, 13), fill=(190, 215, 255, 120))
    save(small(dot, 14, 14), "bo_dot.png")
    for k, name in enumerate(extras.ORDER):
        save(sprite(68, 34, lambda i, name=name: extras.capsule(i, 0, 0, name)), "bo_cap%d.png" % k)
    save(sprite(*SHOT, lambda i: extras.bolt(i, 7, SHOT[1] / 2)), "bo_shot.png")

    film([block(i) for i in range(14)], BW, BH, save, "bo_block.png")

    for size, h in enumerate(HEIGHTS):
        look = paddle(h)
        sticky = sprite(8, h, lambda i: pill(i, 0, 6, 8, h - 12, (70, 255, 100), 4, gloss=False))

        def armed(i, h=h):                      # guns, and a red middle
            extras.gun(i, 12, 0, h)
            pill(i, 19, 40, 12, h - 80, (255, 60, 40), 5)
        for q in range(PIECES):
            for kind, pic, w in (("pad", look, PAD_W), ("glue", sticky, 8), ("gun", sprite(38, h, armed), 38)):
                strip = Image.new("RGBA", (w, PIECE * FRAMES), (0, 0, 0, 0))
                for i in range(FRAMES):
                    top = round(i * (INNER - h) / (FRAMES - 1)) - q * PIECE
                    if top + h > 0 and top < PIECE:
                        part = pic.crop((0, max(0, -top), w, min(h, PIECE - top)))
                        strip.paste(part, (0, i * PIECE + max(0, top)))
                save(strip, "bo_%s%d_%d.png" % (kind, size, q))

    def message(m):
        if m is None:
            return None
        def draw(i):
            d = ImageDraw.Draw(i)
            d.rounded_rectangle(sc(1, 1, MSG[0] - 2, MSG[1] - 2), 16 * S, fill=(14, 16, 48), outline=T["accent"], width=3 * S)
            text(d, MSG[0] / 2, 46, m[0], 46, T["accent"], style="Black")
            text(d, MSG[0] / 2, 90, m[1], 24, (255, 255, 255), style="SemiBold")
        return sprite(MSG[0], MSG[1], draw)
    film([message(m) for m in MESSAGES], MSG[0], MSG[1], save, "bo_message.png")

    def lives(n):
        def draw(i):
            for k in range(n):
                x = 9 + k * 37
                pill(i, x, 6, 16, 52, (255, 70, 60), 7)
                pill(i, x, 18, 16, 28, (205, 216, 236), 2)
        return sprite(LIVES_W, 64, draw)
    film([lives(n) for n in range(6)], LIVES_W, 64, save, "bo_lives.png")

    film([None] + [sprite(70, 36, lambda i, k=k: extras.capsule(i, 1, 1, extras.ORDER[k])) for k in range(7)], 70, 36, save, "bo_extra.png")

    def energy(n):                              # what is left of an extra, in the tube
        def draw(p):
            w = 6 + 118 * n / TIME_STEPS
            p.shine(lambda d: d.rounded_rectangle(sc(6, 7, w, 17), 5 * S, fill=(140, 66, 240)), 3)
            p.shine(lambda d: d.rounded_rectangle(sc(8, 10.5, max(9, w - 2), 13.5), S, fill=(170, 140, 200)), 1)
            d = ImageDraw.Draw(p.img)           # the clamp lies in front of it
            d.rectangle(sc(62, 0, 68, 24), fill=(0, 0, 0))
        return device.light(132, 24, draw)
    film([None] + [energy(n) for n in range(1, TIME_STEPS + 1)], 132, 24, save, "bo_time.png")

    save(sprite(222, 80, lambda i: ImageDraw.Draw(i).rounded_rectangle(sc(0.5, 0.5, 221, 79), 12 * S, fill=T["slot"], outline=T["edge"], width=2 * S)),
         "bo_slot_wide.png")                    # these two are for the start page
    knob = []
    for n in range(64):
        def ring(i, n=n):
            d = ImageDraw.Draw(i)
            d.arc(sc(4, 4, 68, 68), 135, 405, fill=T["panel"], width=8 * S)
            if n:
                for k in range(n):       # the ring runs through the rainbow
                    pos = k / 63 * 6.999
                    c = mix(RAINBOW[int(pos)], RAINBOW[int(pos) + 1], pos - int(pos))
                    d.arc(sc(4, 4, 68, 68), 135 + 270 * k / 63, 135 + 270 * (k + 1.3) / 63, fill=c, width=8 * S)
        knob.append(sprite(72, 72, ring))
    film(knob, 72, 72, save, "bo_knob.png")


def layout(k):
    """The components of the page; k is the module make_skin with its helpers."""
    def only(entry, *handles):
        entry["bounds"]["version"] = 2
        entry["bounds"]["additionalInvalidatingHandles"] = list(handles)
        return entry

    def number(name, param, size, colour, rect):
        e = k.label(name, "Value", size, colour, rect)
        e["componentData"]["data"]["textStyle"]["justification"] = "horizontallyCentred verticallyCentred"
        e["componentData"]["data"]["textStyle"]["font"]["style"] = "Bold"
        e["handle remapping"]["map"] = [{"key": "Data", "value": "Parameter %d" % param}]
        return e

    def puck(name, image, param):
        return k.entry(name, "XYPad", {"version": 1, "xPositionHandle": "Parameter %d" % param,
                                       "yPositionHandle": "Parameter %d" % (param + 1), "image": image}, (FX, FY, PUCK_W, FH))

    e = [k.picture("page", "bo_page.png", (0, 0, 1280, 628))]
    for n in range(1, 8):
        e.append(only(k.picture("field", "bo_field%d.png" % n, (FX + EDGE, FY + EDGE, FW - EDGE, INNER)), "IndexedEnabling/%d/8/Parameter %d" % (n, FIELD)))
    for r in range(ROWS):
        for c in range(COLS):
            e.append(k.film("block", "bo_block.png", 14, CELL0 + r * COLS + c,
                            (FX + BX + c * BW, FY + EDGE + r * BH, BW, BH)))
    for i in range(5):
        e.append(puck("dot", "bo_dot.png", DOT0 + 2 * i))
    for size in range(2):
        for q in range(PIECES):
            rect = (FX + FACE, FY + EDGE + q * PIECE, PAD_W, PIECE)
            shown = "IndexedEnabling/%d/2/Parameter %d" % (size, SIZE)
            e.append(only(k.film("paddle", "bo_pad%d_%d.png" % (size, q), FRAMES, PAD, rect), shown))
            e.append(only(k.film("glue", "bo_glue%d_%d.png" % (size, q), FRAMES, PAD, (rect[0] - 4, rect[1], 8, PIECE)),
                          shown, "IndexedEnabling/1/2/Parameter %d" % GLUE))
            e.append(only(k.film("gun", "bo_gun%d_%d.png" % (size, q), FRAMES, PAD, (rect[0] - 12, rect[1], 38, PIECE)),
                          shown, "IndexedEnabling/1/2/Parameter %d" % LASER))
    for i in range(SHOTS):
        for q in range(2):
            p = SHOT0 + 5 * i
            e.append(only(k.entry("beam", "XYPad", {"version": 1, "xPositionHandle": "Parameter %d" % p, "yPositionHandle": "Parameter %d" % (p + 1 + q),
                                                    "image": "bo_shot.png"}, (FX, FY, PUCK_W, FH)), "IndexedEnabling/1/2/Parameter %d" % (p + 3 + q)))
    for i in range(7):
        e.append(puck("extra", "bo_cap%d.png" % i, CAP_LASER if i == 6 else CAP0 + 2 * i))
    for i in range(3):
        e.append(puck("ball", "bo_ball.png", BALL0 + 2 * i))
    for i, rect in enumerate(SIDE):
        e.append(k.picture("side", "bo_side%d.png" % i, rect))
    e.append(k.film("message", "bo_message.png", len(MESSAGES), MESSAGE, (FX + 500, FY + 200, MSG[0], MSG[1])))
    e.append(device.finger(k, (FX, FY, FW, FH), PADDLE))
    e += device.buttons(k, "ship", RUN)
    e.append(number("score", SCORE, 38, "fff0faff", (230, 566, 194, 42)))
    e.append(number("best", BEST, 38, "ffffbe46", (472, 566, 194, 42)))
    e.append(number("level", LEVEL, 38, "ffff823c", (714, 566, 84, 42)))
    e.append(k.film("lives", "bo_lives.png", 6, LIVES, (840, 549, LIVES_W, 64)))
    e.append(k.film("extra", "bo_extra.png", 8, SHOWN, (1040, 470, 70, 36)))
    e.append(k.film("time", "bo_time.png", TIME_STEPS + 1, TIME, (1126, 476, 132, 24)))
    for i, p in enumerate((k.VOLUME, SPEED, k.FEEL, PADDLE)):
        e.append(device.control(k, "ship tall", (1024, 8 + i * 110), p))
    e.append(device.control(k, "ship wide", (1048, 540), EFFECTS))
    return e


HALF = 251                              # a parameter that is always 0.5 (kDeHalf)


def number(k, name, param, size, colour, rect):
    e = k.label(name, "Value", size, colour, rect)
    style = e["componentData"]["data"]["textStyle"]
    style["justification"], style["font"]["style"] = "horizontallyCentred verticallyCentred", "Bold"
    e["handle remapping"]["map"] = [{"key": "Data", "value": "Parameter %d" % param}]
    return e
