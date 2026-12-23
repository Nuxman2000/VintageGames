"""The page BEAT BELT: pictures and layout, a factory. The pictures in art/factory/ are calculated by factory.cpp (see factory_render.py);
this file cuts them, writes the words on them and says where they are (belt5_draft.py was the draft).

Four belts lead from the far end to the player, one pad at a time rolls down. It gets larger on its way: one XY pad for each belt, colour
and size, all of them listen to the same two parameters DOWN and SIDE. The sled and the three stacks on it share SLED_X.
The numbers must match src/VintageGames.cpp and src/belt_game.h.
"""
import math
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter

from breakout_skin import film, number
from stack_draft import LOOKS, Z, Page, font, mix

# --- parameters, same order as in VintageGames.cpp
PAGE = 403
BEST, SPEED, STYLE, BEAT_VOLUME, MOVE, RUN, SCORE, LEVEL, ROWS, MESSAGE, DOWN, SIDE, SLED_X, FALL, TILE0 = range(756, 771)
LANES, STACKS, COLOURS, HIGH = 4, 3, 4, 9
DROP0 = TILE0 + 20
PILE0 = DROP0 + LANES
LIFE0 = PILE0 + 2 * HIGH
PARTY = LIFE0 + COLOURS
MISSES, COMBO, PILE_RIGHT = PARTY + 1, PARTY + 2, PARTY + 3
NEXT = PILE_RIGHT + HIGH
GEARS, LAMPS_, WHEEL0 = NEXT + 1, NEXT + 2, NEXT + 3
GEAR_STEPS, WHEEL_STEPS = 24, 18         # kGearSteps, kWheelSteps
SIZES, LOOKS_ = 10, COLOURS + 1         # pictures of a pad on its way: kPadSizes; the joker is the fifth colour
LAMPS = 12
CHOICES = {SPEED: ["Slow", "Normal", "Fast"], STYLE: ["Boom Bap", "Electro"], RUN: ["Off", "On"]}
CHOICES.update({TILE0 + i: [str(n) for n in range(1 + LOOKS_ * SIZES)] for i in range(LANES)})
CHOICES.update({DROP0 + i: [str(n) for n in range(1 + LOOKS_)] for i in range(LANES)})
CHOICES.update({i: [str(n) for n in range(2 + LOOKS_)] for i in list(range(PILE0, LIFE0)) + list(range(PILE_RIGHT, PILE_RIGHT + HIGH))})

K = LOOKS["A Drum Machine"]
WHITE, INK = (255, 255, 255), (30, 28, 26)
RED, YELLOW, TEXT, DIM, VALUE, LCD = (196, 44, 28), (246, 200, 60), (38, 36, 34), (96, 90, 80), (24, 40, 34), (140, 172, 140)
FACTORY = os.path.join(os.path.dirname(os.path.abspath(__file__)), "factory")
BAND = [("DRUMS", (224, 66, 48)), ("BASS", (64, 132, 206)), ("CHORDS", (150, 98, 190)), ("MELODY", (240, 190, 50))]
FX, FY, FW, FH = 262, 12, 600, 520
MID, TOP, EDGE = FX + FW // 2, 36, 330          # belts: far end and front edge
NEAR, FAR = 75, 36                              # width of a belt there
THICK = 15                                      # of a pad on the sled
PILE, PILE_Y = (72, 36), 462                     # picture of a pad there, y of the lowest one
SLED, SLED_Y = (236, 48), 484
PLACES = 6                              # of the sled
RX, RW = 878, 392                               # right side
SLOT, SLOT_STEP = (192, 76), 82
CARD, CARD_Y = (212, 64), 130
MSG = (430, 124)
MESSAGES = [None, ("TAP START", "the pads belong to another game"), ("HIT A PAD", "or START"), ("PAUSE", "hit a pad to go on"), ("GAME OVER", "hit a pad for the next game")]


def pen(w, h, colour):
    p = Page(K)
    p.img = Image.new("RGB", (w * Z, h * Z), colour)
    p.light = Image.new("RGB", p.img.size, (0, 0, 0))
    p.d, p.l = ImageDraw.Draw(p.img), ImageDraw.Draw(p.light)
    return p


def sprite(w, h, draw):
    """Drawn on black and on white: the difference is the transparency, so soft edges stay clean"""
    a, b = (pen(w, h, c) for c in ((0, 0, 0), WHITE))
    draw(a)
    draw(b)
    a, b = (q.img.resize((w, h), Image.LANCZOS) for q in (a, b))
    out = Image.new("RGBA", (w, h))
    pa, pb, po = a.load(), b.load(), out.load()
    for y in range(h):
        for x in range(w):
            alpha = max(0, min(255, 255 - max(pb[x, y][i] - pa[x, y][i] for i in range(3))))
            if alpha:
                po[x, y] = tuple(min(255, pa[x, y][i] * 255 // alpha) for i in range(3)) + (alpha,)
    return out


def at(lane, t):
    """lane 0-4 = edges of the belts, t 0 = far end, 1 = front edge -> x, y, size"""
    f = FAR / NEAR
    s = 1 / (1 + (1 - t) * (1 / f - 1))
    return MID + (lane - 2) * NEAR * s, TOP + (EDGE - TOP) * (s - f) / (1 - f), s


def picture(name):
    return Image.open(os.path.join(FACTORY, name + ".png"))


def shadow(img, x, y, w, h, much, soft):
    """A soft shadow at the foot, behind the picture"""
    m = Image.new("L", img.size, 0)
    ImageDraw.Draw(m).ellipse([x - w / 2, y - h / 2, x + w / 2, y + h / 2], fill=much)
    out = Image.new("RGBA", img.size, (0, 0, 0, 0))
    out.putalpha(m.filter(ImageFilter.GaussianBlur(soft)))
    out.alpha_composite(img)
    return out


def belt_pad(n, c):
    """Picture n of the pad on its way; its foot is in the middle, 50/64 of the height"""
    s = (FAR + (NEAR - FAR) * (n + .5) / SIZES) / NEAR
    w, h = pad_size(n)
    img = picture("pad%d" % c).convert("RGBA").resize((w, h), Image.LANCZOS)
    return shadow(img, w / 2, h * 51 / 64, 68 * s, 11 * s, 170, 2.5 * s)


def pad_size(n):
    s = (FAR + (NEAR - FAR) * (n + .5) / SIZES) / NEAR
    return 2 * round(40 * s), round(64 * s)


def over(img, draw):
    """Words and lines on a picture"""
    p = pen(*img.size, (0, 0, 0))
    p.img = img.convert("RGB").resize((img.width * Z, img.height * Z), Image.LANCZOS)
    p.d = ImageDraw.Draw(p.img)
    draw(p)
    return p.img.resize(img.size, Image.LANCZOS)


def press(p, x, y, s, size, c, anchor="mm", style="Bold"):
    """Letters pressed into the metal"""
    p.text(x, y + 1, s, size, (246, 240, 224), anchor, style)
    p.text(x, y, s, size, c, anchor, style)


def glow(p, x, y, s, size, c, anchor="mm"):
    """Letters that shine"""
    q = Image.new("RGB", p.img.size)
    ImageDraw.Draw(q).text((x * Z, y * Z), s, font=font(size, "Black"), fill=mix((0, 0, 0), c, .7), anchor=anchor)
    p.img.paste(ImageChops.screen(p.img, q.filter(ImageFilter.GaussianBlur(4 * Z))))
    p.text(x, y, s, size, c, anchor, "Black")


def background():
    page, hall = picture("panel0").convert("RGB"), picture("hall0").convert("RGB")
    m = Image.new("L", hall.size, 0)            # the hall lies behind the frame
    ImageDraw.Draw(m).rectangle([0, 0, FW, FH], outline=170, width=5)
    page.paste(Image.composite(Image.new("RGB", hall.size), hall, m.filter(ImageFilter.GaussianBlur(5))), (FX, FY))

    def words(p):
        press(p, 128, 33, "BEAT", 34, RED, style="Black")
        press(p, 128, 63, "BELT", 34, TEXT, style="Black")
        glow(p, 357, 61.5, "NEXT", 20, YELLOW)
        for x, v in ((716, .72), (752, .35)):   # two gauges
            for i in range(9):
                a = math.radians(150 + i * 30)
                p.d.line([((x + r * math.cos(a)) * Z, (181 + r * math.sin(a)) * Z) for r in (8, 11)], fill=RED if i > 6 else TEXT, width=Z)
            a = math.radians(150 + v * 240)
            p.d.line([(x * Z, 181 * Z), ((x + 9.5 * math.cos(a)) * Z, (181 + 9.5 * math.sin(a)) * Z)], fill=RED, width=3)
            p.d.ellipse([(x - 2) * Z, 179 * Z, (x + 2) * Z, 183 * Z], fill=TEXT)
        for x, s in ((66, "LEVEL"), (180, "MISSES LEFT")):
            p.text(x, 456, s, 18, mix(VALUE, LCD, .2), style="SemiBold")
        press(p, RX + RW / 2, 25, "ANY PAD", 20, DIM, style="SemiBold")
        p.text(RX + RW / 2, 113, "TURN THE STACKS", 25, TEXT, style="Black")
        x, y = RX + 200, 294
        press(p, x + 96, y + 23, "THESE DISAPPEAR", 17, TEXT, style="Black")
        for i, (s, size, c, style) in enumerate((("COMBO", 22, RED, "Black"), ("what falls makes the", 17, DIM, "SemiBold"), ("next: x 3, x 5, x 8", 17, DIM, "SemiBold"))):
            press(p, x + 96, y + 130 + i * 20, s, size, c, style=style)
        img = picture("pile4").convert("RGBA").resize((58 * Z, 29 * Z), Image.LANCZOS)
        p.img.paste(img, ((x + 14) * Z, (y + 188) * Z), img)
        for i, s in enumerate(("JOKER fits to", "every colour")):
            press(p, x + 80, y + 194 + i * 19, s, 17, TEXT, "lm", "SemiBold")
        for x, s in ((290, "SCORE"), (RX + 28, "BEST")):
            p.text(x, 582, s, 22, mix(VALUE, LCD, .2), "lm", "SemiBold")
    return over(page, words)


def card(i, n):
    """An instrument: n of 12 lamps, 0 = silent"""
    name, c = BAND[i]

    def words(p):
        if n:
            glow(p, 14, 19, name, 21, mix(c, WHITE, .15), "lm")
        else:
            p.text(14, 19, name, 21, (112, 110, 108), "lm", "Black")
    return over(picture("card%d" % n).crop((0, i * 72, CARD[0], i * 72 + CARD[1])), words)


def rounded(img, r):
    m = Image.new("L", (img.width * 4, img.height * 4), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, m.width - 1, m.height - 1], r * 4, fill=255)
    img = img.convert("RGBA")
    img.putalpha(m.resize(img.size, Image.LANCZOS))
    return img


def key(name, box, word, size, ink):
    img = picture(name)
    return over(img.crop(box) if box else img, lambda p: p.text(p.img.width / 2 / Z, 36, word, size, ink, style="Black"))


def ring(n):
    """The arc around a knob of the page"""
    def draw(p):
        for r, w, c in ((26, 5, (90, 14, 8)), (25, 3, (236, 62, 36))):
            if n:
                p.d.arc([(28 - r) * Z, (28 - r) * Z, (28 + r) * Z, (28 + r) * Z], 135, 135 + 270 * n / 63, fill=c, width=w * Z)
    return sprite(56, 56, draw)


def paint(save):
    page = background()
    save(page, "be_page.png")
    for n in range(SIZES):
        for c in range(LOOKS_):
            save(belt_pad(n, c), "be_pad%d%d.png" % (n, c))
    for c in range(LOOKS_ + 1):
        save(picture("pile%d" % c).convert("RGBA"), "be_pile%d.png" % c)
    save(shadow(picture("sled0").convert("RGBA"), SLED[0] / 2, 40, 220, 9, 190, 3), "be_sled.png")
    for i in range(COLOURS):
        film([rounded(card(i, n), 6) for n in range(LAMPS + 1)], *CARD, save, "be_card%d.png" % i)
        film([picture("wheel%d" % n).convert("RGBA") for n in [400] + [i * 100 + s for s in range(WHEEL_STEPS)]], 32, 32, save, "be_wheel%d.png" % i)
    film([None] + [picture("next%d" % c).convert("RGBA") for c in range(LOOKS_)], 116, 70, save, "be_next.png")
    film([picture("gears%d" % n).convert("RGBA") for n in range(GEAR_STEPS)], 138, 104, save, "be_gears.png")
    film([picture("lamps%d" % n).convert("RGBA") for n in range(5)], 72, 30, save, "be_lamps.png")
    film([sprite(212, 26, lambda p: press(p, 106, 12, "YOUR BAND", 20, DIM, style="SemiBold")),
          sprite(212, 26, lambda p: (p.box(0, 0, 212, 26, RED, r=5), p.text(106, 12, "FULL BAND: POINTS x 2", 17, WHITE, style="Bold")))], 212, 26, save, "be_party.png")

    def chances(n):                             # n pads were missed
        def draw(p):
            for i in range(3):
                on = i < 3 - n
                p.box(5.5 + i * 34, 5, 26, 26, mix(LCD, VALUE, .2 if on else .06), r=5)
                p.box(4 + i * 34, 3, 26, 26, VALUE if on else mix(VALUE, LCD, .85), r=5)
        return sprite(108, 36, draw)
    film([chances(n) for n in range(5)], 108, 36, save, "be_misses.png")

    def combo(n):                               # a lit board in front of the gears
        img = Image.new("RGB", (138, 104), (16, 14, 14))
        return rounded(over(img, lambda p: (p.box(3, 3, 132, 98, (30, 12, 10), (150, 34, 22), 6, 2), glow(p, 69, 28, "COMBO", 28, (255, 96, 60)), glow(p, 69, 68, "x %d" % n, 50, (255, 214, 90)))), 6)
    film([None] + [combo(n) for n in (3, 5, 8)], 138, 104, save, "be_combo.png")

    def message(m):
        return rounded(over(picture("sign0"), lambda p: (press(p, MSG[0] / 2, 48, m[0], 46, RED, style="Black"), press(p, MSG[0] / 2, 88, m[1], 22, TEXT, style="SemiBold"))), 10)
    film([m and message(m) for m in MESSAGES], *MSG, save, "be_message.png")
    film([ring(n) for n in range(64)], 56, 56, save, "be_ring.png")
    save(key("start0", None, "START", 31, WHITE).convert("RGBA"), "be_start.png")
    save(key("panel0", (108, 544, 246, 620), "PAUSE", 31, TEXT).convert("RGBA"), "be_pause.png")
    save(key("panel0", (10, 544, 100, 620), "MENU", 23, WHITE).convert("RGBA"), "be_back.png")
    return page


def slots(k):
    return [{"key": "be " + name, "value": k.component([
        k.entry("focus", "Focus", {"version": 1, "backgroundColour": "14000000", "outlineColour": "ffd63e28",
                                   "backgroundInset": 2.0, "outlineThickness": 2.0}, (0, 0, *SLOT), when="WhenFocussed"),
        k.entry("ring", "Knob", {"version": 3, "knobType": "FilmStrip", "filmStrip": "be_ring.png", "numFrames": 64,
                                 "invert": False, "dragOrientation": "Vertical", "handleName": "Data"}, (10, 10, 56, 56)),
        k.label("name", "Name", 19, "ff5e5850", (73, 7, 117, 30)),
        k.label("value", "Value", 24, "ff262422", (73, 34, 117, 34)),
    ], [k.action("Mouse Down", "Q-Link"), k.action("Double Click", "Show Overlay", over),
        k.action("Enter Pressed", "Show Overlay", over)])} for name, over in (("slot", "menu overlay"), ("knob", "knob overlay"))]


def layout(k, count):
    def puck(name, image, x, y, rect, value=0, states=0, param=0):
        e = k.entry(name, "XYPad", {"version": 1, "xPositionHandle": "Parameter %d" % x, "yPositionHandle": "Parameter %d" % y, "image": image}, [round(v) for v in rect])
        if states:                              # visible only while param has this value
            e["bounds"]["version"] = 2
            e["bounds"]["additionalInvalidatingHandles"] = ["IndexedEnabling/%d/%d/Parameter %d" % (value, states, param)]
        return e

    e = [k.picture("page", "be_page.png", (0, 0, 1280, 628))]
    for lane in range(LANES):
        (x0, y0, _), (x1, y1, _) = at(lane + .5, 0), at(lane + .5, 1)
        for n in range(SIZES):
            w, h = pad_size(n)
            foot = h * 50 / 64
            rect = (min(x0, x1) - w / 2, y0 - foot, abs(x1 - x0) + w, y1 - y0 + h)
            for c in range(LOOKS_):
                e.append(puck("pad", "be_pad%d%d.png" % (n, c), DOWN if x1 < x0 else SIDE, DOWN, rect, 1 + c * SIZES + n, 1 + LOOKS_ * SIZES, TILE0 + lane))
        for c in range(LOOKS_):
            e.append(puck("falling", "be_pile%d.png" % c, FALL, FALL, (x1 - PILE[0] / 2, EDGE - 30, PILE[0], PILE_Y - EDGE + 30 + PILE[1]), 1 + c, 1 + LOOKS_, DROP0 + lane))
    way = (PLACES - 1) * NEAR                   # from the first to the last place of the sled
    e.append(puck("sled", "be_sled.png", SLED_X, SLED_X, (MID - way / 2 - SLED[0] / 2, SLED_Y, way + SLED[0], SLED[1])))
    for y in range(HIGH):
        for side in range(STACKS):
            x = MID - way / 2 + (side - 1) * NEAR - PILE[0] / 2
            for c in range(LOOKS_ + 1):
                e.append(puck("stack", "be_pile%d.png" % c, SLED_X, SLED_X, (x, PILE_Y - y * THICK, way + PILE[0], PILE[1]), 1 + c, 2 + LOOKS_, (PILE0 + side * HIGH if side < 2 else PILE_RIGHT) + y))
    for i in range(COLOURS):
        e.append(k.film("card", "be_card%d.png" % i, LAMPS + 1, LIFE0 + i, (22, CARD_Y + i * 72, *CARD)))
        e.append(k.film("wheel", "be_wheel%d.png" % i, 1 + WHEEL_STEPS, WHEEL0 + i, (196, CARD_Y + 4 + i * 72, 32, 32)))
    e.append(k.film("party", "be_party.png", 2, PARTY, (22, 99, 212, 26)))
    e.append(k.film("misses", "be_misses.png", 5, MISSES, (130, 478, 108, 36)))
    e.append(k.film("next", "be_next.png", 1 + LOOKS_, NEXT, (299, 89, 116, 70)))
    e.append(k.film("gears", "be_gears.png", GEAR_STEPS, GEARS, (698, 54, 138, 104)))
    e.append(k.film("lamps", "be_lamps.png", 5, LAMPS_, (770, 166, 72, 30)))
    e.append(k.film("combo", "be_combo.png", 4, COMBO, (698, 54, 138, 104)))
    e.append(k.film("message", "be_message.png", len(MESSAGES), MESSAGE, (FX + (FW - MSG[0]) // 2, FY + 170, *MSG)))
    e.append(k.entry("finger", "Knob", {"version": 3, "knobType": "FilmStrip", "filmStrip": "clear.png", "numFrames": 2,
                                        "invert": False, "dragOrientation": "Horizontal", "handleName": "Data"}, (FX, FY, FW, FH), MOVE))
    for name, on, off, param, rect in (("start", "be_pause.png", "be_start.png", RUN, (108, 544, 138, 76)), ("menu", "be_back.png", "be_back.png", PAGE, (10, 544, 90, 76))):
        e.append(k.entry(name, "Button", {"version": 2, "onImage": on, "offImage": off, "buttonId": 0 if name == "menu" else 1, "numButtonsInGroup": count if name == "menu" else 1,
                                          "handleName": "Data", "gestureBehaviour": "Instant"}, rect, param, focus="Yes"))
    for name, param, size, rect in (("level", LEVEL, 42, (12, 470, 108, 56)), ("score", SCORE, 46, (350, 550, 486, 64)), ("best", BEST, 46, (950, 550, 288, 64))):
        e.append(number(k, name, param, size, "ff1c2c28", rect))
    data = {"version": 1, "handleName": "Data"}
    for x, column in ((RX, (k.VOLUME, BEAT_VOLUME, STYLE, MOVE)), (RX + 200, (SPEED,))):
        for i, param in enumerate(column):
            e.append(k.entry("slot", "be slot" if param in CHOICES else "be knob", data, (x, 212 + i * SLOT_STEP, *SLOT), param, focus="Yes"))
    return e
