"""The devices around SCOPE TENNIS (oscilloscope), COAST RUN (arcade machine), BREAK BEAT BOX and BREAK BEAT BOX DUO (spaceship).

The pictures in art/devices/ are calculated by panels.cpp (see panels_render.py). This file writes the words on them, cuts out
the parts that move and says where the controls are. The pages themselves: make_skin.py, racer_skin.py, breakout_skin.py, duel_skin.py.
"""
import math
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

from breakout_draft import RAINBOW

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = os.path.join(HERE, "..", "..", "..", "tools", "fonts")
Z = 3                                   # everything is drawn larger, then reduced
FRAMES = 64                             # pictures of a knob
WHITE = (255, 255, 255)
GREEN, SCOPE_INK = (120, 255, 170), (34, 40, 48)
AMBER, CYAN, PINK, PALE = (255, 190, 60), (90, 235, 255), (255, 90, 170), (238, 238, 250)
ICE, SHIP_INK = (120, 225, 255), (30, 36, 48)
BUTTON = (88, 540, 112, 80)             # START and PAUSE on all devices
MENU = (10, 540, 72, 80)


def picture(name):
    return Image.open(os.path.join(HERE, "devices", name + ".png")).convert("RGB")


def hexed(c):
    return "ff%02x%02x%02x" % tuple(c)


class Pen:
    def __init__(self, img):
        self.img = img.convert("RGB").resize((img.width * Z, img.height * Z), Image.LANCZOS)
        self.d = ImageDraw.Draw(self.img)

    def font(self, size, style):
        return ImageFont.truetype(os.path.join(FONTS, "TitilliumWeb-%s.ttf" % style), int(size * Z))

    def text(self, x, y, s, size, c, anchor="mm", style="Bold"):
        self.d.text((x * Z, y * Z), s, font=self.font(size, style), fill=c, anchor=anchor)

    def shine(self, draw, blur, times=1):
        """draw(d) paints on black; it is added with a halo around it"""
        q = Image.new("RGB", self.img.size)
        draw(ImageDraw.Draw(q))
        halo = q.filter(ImageFilter.GaussianBlur(blur * Z))
        for _ in range(times):
            self.img.paste(ImageChops.screen(self.img, halo))
        self.img.paste(ImageChops.screen(self.img, q))
        self.d = ImageDraw.Draw(self.img)

    def done(self):
        return self.img.resize((self.img.width // Z, self.img.height // Z), Image.LANCZOS)


def light(w, h, draw):
    """Something that shines, drawn by draw(pen) on black: the darkness becomes transparent"""
    p = Pen(Image.new("RGB", (w, h)))
    draw(p)
    img = p.done()
    r, g, b = img.split()
    alpha = ImageChops.lighter(ImageChops.lighter(r, g), b)
    out = Image.new("RGBA", (w, h))
    a, c, o = alpha.load(), img.load(), out.load()
    for y in range(h):
        for x in range(w):
            if a[x, y] > 3:
                o[x, y] = tuple(min(255, v * 255 // a[x, y]) for v in c[x, y]) + (a[x, y],)
    return out


def film(frames, save, name):
    w, h = next(f.size for f in frames if f)
    assert h * len(frames) <= 8192, name
    img = Image.new("RGBA", (w, h * len(frames)), (0, 0, 0, 0))
    for i, f in enumerate(frames):
        if f:
            img.paste(f, (0, i * h))
    save(img, name)


def disc(name, radius, count=FRAMES):
    """The turning part of a knob, cut out as a circle"""
    img = picture(name)
    s = img.width
    m = Image.new("L", (s * 4, s * 4), 0)
    c = s * 2
    ImageDraw.Draw(m).ellipse([c - radius * 4, c - radius * 4, c + radius * 4, c + radius * 4], fill=255)
    m = m.resize((s, s), Image.LANCZOS)
    out = []
    for i in range(count):
        f = img.crop((0, i * s, s, (i + 1) * s)).convert("RGBA")
        f.putalpha(m)
        out.append(f)
    return out


def lamps(size, r, n, amount, cx=None):
    """The ring of lamps around a knob of the spaceship"""
    c = size / 2

    def draw(p):
        for i in range(n):
            if i > amount * (n - 1) + .01:
                break
            a, pos = math.radians(135 + 270 * i / (n - 1)), i / (n - 1) * 6.99
            colour = tuple(int(u + (v - u) * (pos % 1)) for u, v in zip(RAINBOW[int(pos)], RAINBOW[int(pos) + 1]))
            x, y = c + r * math.cos(a), c + r * math.sin(a)
            p.shine(lambda d: d.ellipse([(x - 2.4) * Z, (y - 2.4) * Z, (x + 2.4) * Z, (y + 2.4) * Z], fill=colour), 1.6)
    return light(size, size, draw)


# --------------------------------------------------------------------------------------------------- digits of seven bars
SEGMENTS = {"0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd", "6": "afgedc", "7": "abc", "8": "abcdefg", "9": "abcdfg"}


def digit(d, x, y, h, on, colour):
    w, t = h * .52, h * .13
    lean = lambda a, b: ((x + a + (h - b) * .10) * Z, (y + b) * Z)
    for s, (x0, y0, x1, y1) in dict(a=(0, 0, w, 0), g=(0, h / 2, w, h / 2), d=(0, h, w, h), f=(0, 0, 0, h / 2), b=(w, 0, w, h / 2), e=(0, h / 2, 0, h), c=(w, h / 2, w, h)).items():
        if s in on:
            gx, gy = (t * .65, 0) if y0 == y1 else (0, t * .65)
            d.line([lean(x0 + gx, y0 + gy), lean(x1 - gx, y1 - gy)], fill=colour, width=int(t * Z))


class Digits:
    """A number of n digits, right edge at x; one film for the digits 0-9 (0 = dark, so frame = digit + 1)"""
    def __init__(self, name, right, y, h, n, colour):
        self.name, self.y, self.h, self.n, self.colour, self.step = name, y, h, n, colour, round(h * .74)
        self.left = right - n * self.step

    def dark(self, p):
        for i in range(self.n):
            digit(p.d, self.left + i * self.step, self.y, self.h, "abcdefg", tuple(v // 9 + 8 for v in self.colour))

    def paint(self, save):
        w, h = self.step + 12, self.h + 12
        film([None] + [light(w, h, lambda p, i=i: p.shine(lambda d: digit(d, 6, 6, self.h, SEGMENTS[str(i)], self.colour), 2.2, 2)) for i in range(10)], save, "ra_digit_%s.png" % self.name)

    def layout(self, k, first):                 # first = parameter of the leftmost digit
        return [k.film("digit", "ra_digit_%s.png" % self.name, 11, first + i, (self.left + i * self.step - 6, self.y - 6, self.step + 12, self.h + 12)) for i in range(self.n)]


# --------------------------------------------------------------------------------------------------- the controls
SLOTS = {}


def slot(key, size, name, frames, ring, value, points, colour, over, drag="Vertical"):
    """A control without a picture behind it: ring = its film (place inside the control), value = where its value stands"""
    SLOTS[key] = (size, name, frames, ring, value, points, colour, over, drag)


def slots(k):
    out = []
    for key, (size, name, frames, ring, value, points, colour, over, drag) in SLOTS.items():
        v = k.label("value", "Value", points, hexed(colour), value)
        v["componentData"]["data"]["textStyle"]["justification"] = "horizontallyCentred verticallyCentred"
        v["componentData"]["data"]["textStyle"]["font"]["style"] = "Bold"
        out.append({"key": key, "value": k.component([
            k.entry("focus", "Focus", {"version": 1, "backgroundColour": "14ffffff", "outlineColour": hexed(colour), "backgroundInset": 2.0, "outlineThickness": 2.0},
                    (0, 0, *size), when="WhenFocussed"),
            k.entry("ring", "Knob", {"version": 3, "knobType": "FilmStrip", "filmStrip": name, "numFrames": frames, "invert": False, "dragOrientation": drag,
                                     "handleName": "Data"}, ring), v],
            [k.action("Mouse Down", "Q-Link"), k.action("Double Click", "Show Overlay", over), k.action("Enter Pressed", "Show Overlay", over)])})
    return out


def control(k, key, place, param):
    kind = key + (" choice" if key + " choice" in SLOTS and param in k.CHOICES else "")
    return k.entry("slot", kind, {"version": 1, "handleName": "Data"}, (*place, *SLOTS[kind][0]), param, focus="Yes")


def both(key, *rest, **more):
    """The same control for a number (big knob on a double tap) and for a list"""
    slot(key, *rest, "knob overlay", **more)
    slot(key + " choice", *rest, "menu overlay", **more)


both("scope tall", (246, 104), "dv_knob_scope.png", FRAMES, (10, 16, 72, 72), (96, 50, 138, 40), 24, GREEN)
both("scope slider", (246, 104), "dv_slider.png", FRAMES, (0, 54, 246, 44), (134, 10, 100, 36), 24, GREEN, drag="Horizontal")
both("scope last", (246, 80), "dv_knob_scope2.png", FRAMES, (7, 9, 62, 62), (84, 36, 150, 34), 20, GREEN)
both("scope wide", (196, 80), "dv_knob_scope2.png", FRAMES, (7, 9, 62, 62), (82, 36, 104, 34), 20, GREEN)
both("arcade side", (246, 70), "dv_knob_arcade.png", FRAMES, (16, 11, 48, 48), (86, 34, 148, 28), 21, AMBER)
slot("arcade wheel", (246, 70), "dv_wheel.png", 61, (6, 1, 68, 68), (86, 34, 148, 28), 21, AMBER, "knob overlay", drag="Horizontal")
both("arcade mode", (222, 80), "dv_knob_arcade.png", FRAMES, (14, 17, 48, 48), (82, 40, 130, 28), 20, AMBER)
both("ship tall", (246, 104), "dv_knob_ship.png", FRAMES, (6, 4, 96, 96), (110, 50, 122, 34), 23, ICE)
both("ship wide", (222, 80), "dv_knob_ship2.png", FRAMES, (5, 5, 72, 72), (86, 40, 122, 26), 20, ICE)
both("ship extras", (246, 80), "dv_knob_ship2.png", FRAMES, (7, 4, 72, 72), (88, 39, 144, 26), 20, ICE)


def buttons(k, device, run):
    data = {"version": 2, "numButtonsInGroup": 1, "handleName": "Data", "gestureBehaviour": "Instant"}
    back = dict(data, onImage="dv_menu_%s.png" % device, offImage="dv_menu_%s.png" % device, buttonId=0, numButtonsInGroup=k.menu.COUNT)
    keys = dict(data, onImage="dv_pause_%s.png" % device, offImage="dv_start_%s.png" % device, buttonId=1)
    return [k.entry("menu", "Button", back, MENU, k.menu.PAGE, focus="Yes"), k.entry("start", "Button", keys, BUTTON, run, focus="Yes")]


def finger(k, rect, param, drag="Vertical"):
    """An invisible knob over the field: a finger moves the paddle and never reaches the pucks"""
    return k.entry("finger", "Knob", {"version": 3, "knobType": "FilmStrip", "filmStrip": "clear.png", "numFrames": 2, "invert": False, "dragOrientation": drag,
                                      "handleName": "Data"}, rect, param)


# --------------------------------------------------------------------------------------------------- pages
def scope(p):
    ink, grey = SCOPE_INK, (176, 172, 158)
    p.text(510, 518, "SCOPE TENNIS   \u00b7   MODEL 72", 15, (196, 200, 200), style="SemiBold")
    p.shine(lambda d: d.ellipse([987 * Z, 57 * Z, 993 * Z, 63 * Z], fill=(255, 60, 40)), 3, 2)

    def ticks(x, y, r, n):
        for i in range(n):
            a = math.radians(135 + 270 * i / (n - 1))
            p.d.line([((x + q * math.cos(a)) * Z, (y + q * math.sin(a)) * Z) for q in (r + 3, r + 8)], fill=ink, width=int(1.5 * Z))
    for y, name in ((0, "LEFT"), (330, "RIGHT")):
        p.text(1040, 36 + y, name, 24, ink, "lm", "Black")
        for i in range(21):
            x = 1046 + i * 10.1
            p.d.line([(x * Z, (107 + y) * Z), (x * Z, (107 + y + (8 if i % 5 == 0 else 5)) * Z)], fill=ink, width=Z)
    for y, name, n in ((170, "PLAYERS", 3), (280, "BALL", 4)):
        p.text(1122, y - 18, name, 22, ink, "lm", "Black")
        ticks(1070, y, 34, n)
    for y, name, n in ((492, "STRIP FEEL", 3), (580, "WHEELS", 5)):
        p.text(1110, y - 19, name, 19, ink, "lm", "Black")
        ticks(1062, y, 29, n)
    for i, (name, n) in enumerate((("COMPUTER", 3), ("GEAR", 4), ("PICTURES", 4), ("VOLUME", 11))):
        p.text(300 + i * 200, 560, name, 19, ink, "lm", "Black")
        ticks(256 + i * 200, 580, 29, n)
    for y in (118, 227, 337, 452):
        p.d.line([(1034 * Z, y * Z), (1260 * Z, y * Z)], fill=grey, width=Z)
    for x in (411, 611, 811):
        p.d.line([(x * Z, 550 * Z), (x * Z, 610 * Z)], fill=grey, width=Z)


def tube(w, h):
    """The dark screen of the oscilloscope with its raster and the light of the room on the glass"""
    m = Image.new("L", (w // 4, h // 4))
    for y in range(m.height):
        for x in range(m.width):
            a, b = x / m.width * 2 - 1, y / m.height * 2 - 1
            m.putpixel((x, y), int(255 * max(0, 1 - .42 * (a * a + b * b))))
    m = m.resize((w * Z, h * Z), Image.BICUBIC)
    img = Image.composite(Image.new("RGB", m.size, (10, 52, 38)), Image.new("RGB", m.size, (1, 6, 5)), m)
    d, line = ImageDraw.Draw(img), (26, 84, 62)
    for i in range(1, 10):
        d.line([(w * Z * i / 10, 0), (w * Z * i / 10, h * Z)], fill=line, width=Z)
    for i in range(1, 6):
        d.line([(0, h * Z * i / 6), (w * Z, h * Z * i / 6)], fill=line, width=Z)
    for i in range(1, 50):
        d.line([(w * Z * i / 50, h * Z / 2 - 4 * Z), (w * Z * i / 50, h * Z / 2 + 4 * Z)], fill=line, width=Z)
    glass = Image.new("L", m.size, 0)
    ImageDraw.Draw(glass).polygon([(0, 0), (330 * Z, 0), (120 * Z, h * Z), (0, h * Z)], fill=13)
    img.paste(Image.new("RGB", m.size, (210, 235, 255)), (0, 0), glass.filter(ImageFilter.GaussianBlur(10 * Z)))
    return img


NUMBERS = {"time": Digits("time", 291, 573, 32, 2, (255, 70, 60)), "score": Digits("score", 525, 573, 32, 6, AMBER), "best": Digits("best", 775, 573, 32, 6, CYAN),
           "stage": Digits("stage", 892, 575, 27, 2, PINK), "speed": Digits("speed", 1174, 143, 24, 3, AMBER)}
DIAL = (1147, 104)


def arcade(p):
    # the sign: sunset, stripes, name; lit from behind
    x0, y0, w, h = 14, 9, 992, 38
    sign = Image.new("RGB", (w * Z, h * Z))
    d = ImageDraw.Draw(sign)
    stops = [(60, 30, 150), (226, 50, 150), (255, 130, 70), (255, 214, 90)]
    for y in range(h * Z):
        t = y / (h * Z - 1) * 2.999
        a, b = stops[int(t)], stops[int(t) + 1]
        d.line([(0, y), (w * Z, y)], fill=tuple(int(a[i] + (b[i] - a[i]) * (t % 1)) for i in range(3)))
    for side in (0, 1):
        for i, c in enumerate(((40, 210, 220), (255, 240, 220), (255, 60, 150))):
            x = 214 + i * 22
            d.polygon([((w - a if side else a) * Z, b * Z) for a, b in ((x, 0), (x + 13, 0), (x - 11, h), (x - 24, h))], fill=c)
    word = Image.new("L", sign.size, 0)
    ImageDraw.Draw(word).text((w * Z / 2, h * Z / 2 - Z), "COAST  RUN", font=p.font(40, "Black"), fill=255, anchor="mm")
    word = word.transform(word.size, Image.AFFINE, (1, .25, -.25 * h * Z / 2, 0, 1, 0), Image.BICUBIC)
    sign.paste((50, 10, 90), (2 * Z, 2 * Z), word.filter(ImageFilter.MaxFilter(7)))
    sign.paste((255, 250, 235), (0, 0), word)
    shade = Image.new("L", (w, 1))
    for x in range(w):                          # two tubes behind the sign
        shade.putpixel((x, 0), int(200 + 55 * math.sin(x / w * 2 * math.pi - math.pi / 2)))
    p.img.paste(ImageChops.multiply(sign, Image.merge("RGB", [shade.resize(sign.size)] * 3)), (x0 * Z, y0 * Z))
    p.d = ImageDraw.Draw(p.img)
    cx, cy = DIAL
    for i in range(31):
        a, big = math.radians(150 + i * 8), i % 5 == 0
        c = (255, 60, 70) if i >= 25 else PALE
        p.d.line([((cx + q * math.cos(a)) * Z, (cy + q * math.sin(a)) * Z) for q in (68 if big else 73, 80)], fill=c, width=int((2.6 if big else 1.4) * Z))
        if big:
            p.text(cx + 55 * math.cos(a), cy + 55 * math.sin(a), str(i * 10), 15, c, style="SemiBold")
    p.text(cx, 180, "KM/H", 13, PALE, style="SemiBold")
    p.text(1040, 212, "GAS", 14, PALE, "lm", "Black")
    for i in range(16):
        p.d.rounded_rectangle([(1072 + i * 11.4) * Z, 206 * Z, (1081 + i * 11.4) * Z, 218 * Z], 2 * Z, fill=(38, 34, 44))
    for i, name in enumerate(("VOLUME", "MUSIC", "TRAFFIC", "STEERING")):
        p.text(1110, 247 + 76 * i, name, 19, PALE, "lm", "Bold")
    for x, name in ((267, "TIME"), (453, "SCORE"), (703, "BEST"), (935, "STAGE")):
        p.text(x, 553, name, 16, PALE, style="Bold")
    for i in range(11):
        p.d.ellipse([(900 + i * 11) * Z, 584 * Z, (908 + i * 11) * Z, 592 * Z], fill=(54, 28, 14))
    p.text(1130, 563, "STEER MODE", 16, PALE, "lm", "Bold")
    for n in NUMBERS.values():
        n.dark(p)


def names(p, y, name):                          # a tall control of the spaceship
    p.text(1131, y + 29, name, 21, SHIP_INK, "lm", "Black")
    dark_lamps(p, 1078, y + 52, 38, 19)


def dark_lamps(p, x, y, r, n):
    for i in range(n):
        a = math.radians(135 + 270 * i / (n - 1))
        u, v = x + r * math.cos(a), y + r * math.sin(a)
        p.d.ellipse([(u - 2.2) * Z, (v - 2.2) * Z, (u + 2.2) * Z, (v + 2.2) * Z], fill=(62, 68, 80))


def ship(p):
    for i, name in enumerate(("VOLUME", "BALL SPEED", "STRIP FEEL", "PADDLE")):
        names(p, 8 + 110 * i, name)
    for x, name in ((327, "SCORE"), (569, "BEST"), (756, "LEVEL")):
        p.text(x, 553, name, 15, SHIP_INK, style="Black")
    p.text(1131, 563, "EFFECTS", 17, SHIP_INK, "lm", "Black")
    dark_lamps(p, 1089, 581, 29, 15)


PLAYERS = ((206, 34, 34), (20, 92, 206))


def duo(p):
    for i, y in enumerate((8, 118)):
        p.text(1149, y + 20, "PLAYER %d" % (i + 1), 22, PLAYERS[i], style="Black")
        p.text(1149, y + 86, "tap to change", 17, SHIP_INK, style="Bold")
    names(p, 228, "BALL")
    names(p, 338, "WINS AT")
    p.text(1110, 469, "EXTRAS", 19, SHIP_INK, "lm", "Black")
    dark_lamps(p, 1067, 488, 29, 15)
    for i, x in enumerate((212, 846)):
        p.text(x + 30, 581, "PLAYER %d" % (i + 1), 36, PLAYERS[i], "lm", "Black")
    p.text(741, 557, "LAST HIT", 15, SHIP_INK, style="Black")


WORDS = {"scope": (SCOPE_INK, (250, 250, 236), SCOPE_INK), "arcade": (WHITE, (60, 24, 10), (10, 50, 20)), "ship": (WHITE, (60, 24, 10), (8, 44, 24))}


def page(device):
    """The whole device with its words, three times as large (a Pen)"""
    p = Pen(picture(device))
    globals()[device](p)
    p.text(46, 580, "MENU", 18, WORDS.get(device, WORDS["ship"])[0], style="Black")
    return p


def paint(save):
    for device in ("scope", "arcade", "ship"):
        for name, src, box, ink in (("menu", picture(device), MENU, 0), ("pause", picture(device), BUTTON, 1), ("start", picture("start_" + device), BUTTON, 2)):
            off = (84, 538) if name == "start" else (0, 0)
            img = src.crop((box[0] - off[0], box[1] - off[1], box[0] + box[2] - off[0], box[1] + box[3] - off[1]))
            p = Pen(img)
            words = WORDS[device]
            c = words[ink] if device != "scope" or name != "pause" else SCOPE_INK
            if device == "scope" and name == "start":
                c = (250, 250, 236)
            p.text(box[2] / 2, 40, name.upper(), 18 if ink == 0 else 26, c, style="Black")
            save(p.done().convert("RGBA"), "dv_%s_%s.png" % (name, device))
    film(disc("knob_scope", 34.5), save, "dv_knob_scope.png")
    film(disc("knob_scope2", 29.5), save, "dv_knob_scope2.png")
    film(disc("knob_arcade", 22.5), save, "dv_knob_arcade.png")
    film(disc("wheel", 31.5, 61), save, "dv_wheel.png")
    for name, size, r, n, radius in (("knob_ship", 96, 38, 19, 30.5), ("knob_ship2", 72, 29, 15, 24)):
        frames = []
        for i, turning in enumerate(disc(name, radius)):
            f = lamps(size, r, n, i / (FRAMES - 1))
            f.alpha_composite(turning, ((size - turning.width) // 2,) * 2)
            frames.append(f)
        film(frames, save, "dv_%s.png" % name)
    cap = picture("cap").convert("RGBA")        # the handle with its shadow; its sides fade into the plate
    m = Image.new("L", cap.size, 0)
    for x in range(cap.width):
        for y in range(cap.height):
            m.putpixel((x, y), max(0, min(255, int((min(x, cap.width - 1 - x) - 6) * 36))))
    cap.putalpha(m)
    frames = []
    for i in range(FRAMES):
        f = Image.new("RGBA", (246, 44), (0, 0, 0, 0))
        f.paste(cap, (round(22 + 202 * i / (FRAMES - 1)) - 30 if i else -8, 0))
        frames.append(f)
    film(frames, save, "dv_slider.png")

    # what moves on the arcade machine
    def needle(n):
        def draw(i):
            d = ImageDraw.Draw(i)
            a = math.radians(150 + n * 8)
            tip = lambda r, o=0: ((75 + r * math.cos(a + o)) * Z, (75 + r * math.sin(a + o)) * Z)
            d.polygon([tip(72), tip(7, 1.6), tip(14, math.pi), tip(7, -1.6)], fill=(255, 92, 52, 255))
            d.ellipse([66 * Z, 66 * Z, 84 * Z, 84 * Z], fill=(200, 202, 212, 255), outline=(60, 60, 70, 255), width=Z)
        img = Image.new("RGBA", (150 * Z, 150 * Z), (255, 92, 52, 0))
        draw(img)
        return img.resize((150, 150), Image.LANCZOS)
    film([needle(n) for n in range(31)], save, "ra_needle.png")

    def gas(n):                                 # 10 = nothing, 20 = full gas, 0 = brake
        def draw(p):
            for i in range(round(abs(n - 10) * 1.6)):
                c = (255, 60, 60) if n < 10 or i >= 13 else (70, 255, 120) if i < 9 else (255, 210, 50)
                p.shine(lambda d: d.rounded_rectangle([(6 + i * 11.4) * Z, 4 * Z, (15 + i * 11.4) * Z, 16 * Z], 2 * Z, fill=c), 1.5)
        return light(192, 20, draw)
    film([gas(n) for n in range(21)], save, "ra_gas.png")

    def way(n):
        def draw(p):
            for i in range(11):
                if i < n / 40 * 11 - .01:
                    p.shine(lambda d: d.ellipse([(6 + i * 11) * Z, 4 * Z, (14 + i * 11) * Z, 12 * Z], fill=(255, 140, 50)), 1.5)
        return light(130, 16, draw)
    film([way(n) for n in range(41)], save, "ra_way.png")
    for n in NUMBERS.values():
        n.paint(save)
