"""The page COAST RUN: pictures and layout. Called by make_skin.py.

The road is no picture of the skin: the plugin draws it live into the canvas (src/road_screen.h, src/screendraw.cpp). The
drawing thread finds the canvas on the screen by its first and last column, which carry two alternating dark colours.
What the canvas shows by itself (art/road_start.png, the start of the drive) is only seen if an MPC does not let the plugin draw.

The numbers must match src/VintageGames.cpp and src/road_screen.h.
"""
import os
import re

from PIL import Image, ImageDraw

from breakout_draft import FH, FW, FX, FY, HERE, S, font, sc, text
from parts import sprite
import device_skin as device

FIRST = 182                             # first parameter of this page
BEST, STEER, TRAFFIC, MODE, RUN, SCORE, TIME, STAGE, SPEED, PEDAL, WAY, MESSAGE, ROAD0 = range(FIRST, FIRST + 13)
HILLS = ROAD0 + 6
CAR_X, CAR_Y, LOOK, CAR0 = range(HILLS + 1, HILLS + 5)
LOOKS = 28                              # these parameters have no picture any more since 4.0.0, but they have to stay
STRIP_NO, DETAIL = CAR0 + 9, CAR0 + 10
SCENE, GATE_X, GATE_Y, GATE = range(DETAIL + 1, DETAIL + 5)
SCENES, GATES, ROADS = 3, 24, 6
FINGER, RATE = 888, 889                 # since 4.0.0: the finger on the road; pictures a second
MSG = (420, 110)
MESSAGES = [None, ("HIT ANY PAD", "keep it down: that is the gas"), ("PAUSE", "hit any pad"), ("CHECKPOINT!", "extra time"),
            ("TIME OVER", "hit any pad to drive again"), ("TAP START", "or turn the steering knob")]
CHOICES = {TRAFFIC: ["None", "Few", "Normal", "Heavy"], MODE: ["Direct", "Wheel"], RUN: ["Off", "On"],
           LOOK: ["Left", "Straight", "Right"], STRIP_NO: [str(n + 1) for n in range(ROADS * SCENES)], SCENE: ["Coast", "Country", "Winter"],
           GATE: [str(n) for n in range(2 * GATES + 1)], DETAIL: ["Full", "Half"], RATE: ["20 / s", "30 / s", "40 / s", "60 / s"]}
CHOICES.update({CAR0 + 3 * i + 2: [str(n) for n in range(LOOKS)] for i in range(3)})
DIGITS = 866                            # since 3.6.0: the digits of time, score, best, stage and speed
VIEW = (18, 64, 984, 458)               # what the machine leaves free of the field
CORNER = 16
CANVAS = (VIEW[0] - 1, VIEW[1] - 1, VIEW[2] + 2, VIEW[3] + 2)       # with a frame of one pixel for the marks
LETTER = (11, 22)                       # small letters for the line in the pause


def marks():
    with open(os.path.join(HERE, "..", "src", "screendraw.h"), encoding="utf-8") as f:
        found = dict(re.findall(r"#define SCR_MARK_(\w_\w) 0x(\w{6})", f.read()))
    return {k: tuple(bytes.fromhex(v)) for k, v in found.items()}


def paint(save):
    machine = device.page("arcade").done().convert("RGB")
    x0, y0, w, h = VIEW
    glass = Image.open(os.path.join(HERE, "road_start.png")).convert("RGB")
    m = Image.new("L", (w * 4, h * 4), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, w * 4 - 1, h * 4 - 1], CORNER * 4, fill=255)
    m = m.resize((w, h), Image.LANCZOS)
    dark = Image.new("RGB", (w, h), (10, 8, 14))
    machine.paste(Image.composite(glass, dark, m), (x0, y0))
    c, canvas = marks(), machine.crop((CANVAS[0], CANVAS[1], CANVAS[0] + CANVAS[2], CANVAS[1] + CANVAS[3]))
    for y in range(canvas.height):
        canvas.putpixel((0, y), c["L_B" if y & 1 else "L_A"])
        canvas.putpixel((canvas.width - 1, y), c["R_B" if y & 1 else "R_A"])
    save(canvas, "ra_canvas.png")
    ImageDraw.Draw(machine).rectangle([CANVAS[0], CANVAS[1], CANVAS[0] + CANVAS[2] - 1, CANVAS[1] + CANVAS[3] - 1], fill=(10, 8, 14))
    save(machine.convert("RGBA"), "ra_page.png")


def message(m):
    def draw(i):
        d = ImageDraw.Draw(i)
        d.rounded_rectangle(sc(1, 1, MSG[0] - 2, MSG[1] - 2), 16 * S, fill=(34, 14, 72), outline=(255, 214, 40), width=3 * S)
        text(d, MSG[0] / 2, 42, m[0], 44, (255, 214, 40), style="Black")
        text(d, MSG[0] / 2, 84, m[1], 23, (255, 255, 255), style="SemiBold")
    return sprite(MSG[0], MSG[1], draw)


def write_header(path):
    """src/road_text.h: the messages and small letters, column by column, for the drawing thread"""
    all_ = Image.new("RGBA", (MSG[0] * (len(MESSAGES) - 1), MSG[1]))
    for i, m in enumerate(MESSAGES[1:]):
        all_.paste(message(m), (i * MSG[0], 0))
    q = all_.quantize(64, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    pal = q.getpalette("RGBA")
    pal = [pal[4 * i + 3] << 24 | pal[4 * i] << 16 | pal[4 * i + 1] << 8 | pal[4 * i + 2] for i in range(len(pal) // 4)] + [0] * 64
    px = q.load()
    quoted = lambda v: '"' + "".join("\\%03o" % c for c in v) + '"'
    w, h = LETTER
    letters = []
    for n in range(64):
        big = Image.new("L", (w * S, h * S), 0)
        ImageDraw.Draw(big).text((w * S // 2, h * S // 2 - S), chr(32 + n), font=font(17, "Bold"), fill=255, anchor="mm")
        i = big.resize((w, h), Image.LANCZOS).load()
        letters += [i[x, y] for x in range(w) for y in range(h)]
    with open(path, "w", encoding="ascii", newline="\n") as f:
        f.write("// made by art/racer_skin.py: the messages of COAST RUN and small letters (Titillium Web, SIL Open Font License), column by column\n#pragma once\n#include <cstdint>\nnamespace road {\n")
        f.write("constexpr int kTexts = %d, kTextW = %d, kTextH = %d, kLetters = 64, kLetterW = %d, kLetterH = %d;\n" % (len(MESSAGES) - 1, *MSG, w, h))
        f.write("static const uint32_t kTextPal[64] = {%s};\n" % ",".join("0x%08X" % c for c in pal[:64]))
        f.write("static const char kTextPixels[] = %s;\n" % quoted([px[x, y] for x in range(q.width) for y in range(q.height)]))
        f.write("static const char kLetterPixels[] = %s;\n} // namespace road\n" % quoted(letters))


def layout(k):
    e = [k.picture("page", "ra_page.png", (0, 0, 1280, 628)), k.picture("canvas", "ra_canvas.png", CANVAS)]
    # The finger has a parameter of its own. With that of the steering the MPC would paint this place, and so the canvas below, at every turn of the knob.
    e.append(device.finger(k, (FX, FY + 300, FW, FH - 300), FINGER, "Horizontal"))
    e += device.buttons(k, "arcade", RUN)
    e.append(k.film("needle", "ra_needle.png", 31, SPEED, (device.DIAL[0] - 75, device.DIAL[1] - 75, 150, 150)))
    e.append(k.film("pedal", "ra_gas.png", 21, PEDAL, (1066, 202, 192, 20)))
    first = DIGITS
    for name in ("time", "score", "best", "stage", "speed"):
        e += device.NUMBERS[name].layout(k, first)
        first += device.NUMBERS[name].n
    e.append(k.film("way", "ra_way.png", 41, WAY, (894, 580, 130, 16)))
    for i, (kind, p) in enumerate((("side", k.VOLUME), ("side", k.menu.MUSIC), ("side", TRAFFIC), ("wheel", STEER))):     # as the Q-Links
        e.append(device.control(k, "arcade " + kind, (1024, 230 + 76 * i), p))
    e.append(device.control(k, "arcade mode", (1048, 540), MODE))
    return e
