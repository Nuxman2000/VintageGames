"""The pages of the games that the plugin draws live: Break Beat Box, Duo, Beat Belt, Pinball, Astro Slay. Called by make_skin.py.

Each page is a canvas with controls beside it; the devices around it are in live_frames.py. The canvas has a left and a right edge of two alternating colours (src/screendraw.h); the drawing thread
looks for them. Nothing on these pages shows the place of ship, sled or paddle: a control that changes while you play makes the MPC paint over the live
picture. The numbers must match src/VintageGames.cpp and src/game_screen.h.
"""
import os

from PIL import Image, ImageDraw, ImageFont

import live_frames as frames
import racer_skin
from device_skin import FONTS

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.normpath(os.path.join(HERE, "..", "src"))
FIRST = 890                                         # first parameter of these pages
RUN, MUSIC, LEFT, RIGHT, SPEED, PLAYERS, LEARN, NOTE0 = range(FIRST, FIRST + 8)
FINGER_L, FINGER_R, STYLE, CONTROL = range(NOTE0 + 3, NOTE0 + 7)
CHOICES = {RUN: ["Off", "On"], MUSIC: ["Off", "On"], SPEED: ["Slow", "Normal", "Fast"], PLAYERS: ["1 Player", "2 Players"], LEARN: ["Off", "On"],
           STYLE: ["Boom Bap", "Electro"], CONTROL: ["Ask", "Q-Link", "Pads"]}
CW, CH = 1000, 524                                  # what the plugin draws into
CANVAS = (17, 5, CW + 2, CH + 2)                    # not further left: the One+ has a strip of its own over the first ten points of the screen
SIZES = {"Small": (20, "SemiBold"), "Big": (38, "Bold"), "Huge": (72, "Black")}
PAGES = (2, 5, 4, 6, 7)                             # Break Beat Box, Duo, Beat Belt, Pinball, Astro Slay


def font(size, style):
    return ImageFont.truetype(os.path.join(FONTS, "TitilliumWeb-%s.ttf" % style), size)


def write_font():
    """src/font.h: the letters of the messages and points that the plugin writes into the canvas"""
    with open(os.path.join(SRC, "font.h"), "w", encoding="utf-8", newline="\n") as o:
        o.write("// Made by art/live_skin.py from Titillium Web (SIL Open Font License). Letters 32..95, column by column.\n#pragma once\n#include <cstdint>\n")
        o.write("struct Glyph { int at, w, advance; };\nstruct Font { int h; const Glyph* glyph; const uint8_t* bits; };\n")
        for name, (size, style) in SIZES.items():
            f = font(size, style)
            h, up = int(size * 1.12), int(size * 0.27)
            glyphs, bits = [], []
            for code in range(32, 96):
                adv = max(1, round(f.getlength(chr(code))))
                w = adv + 2
                img = Image.new("L", (w, h), 0)
                ImageDraw.Draw(img).text((1, -up), chr(code), fill=255, font=f)
                glyphs.append((len(bits), w, adv))
                px = img.load()
                bits += [px[x, y] for x in range(w) for y in range(h)]
            o.write("static const Glyph kGlyph%s[64] = {%s};\n" % (name, ",".join("{%d,%d,%d}" % g for g in glyphs)))
            o.write("static const uint8_t kBits%s[%d] = {%s};\n" % (name, len(bits), ",".join(map(str, bits))))
            o.write("static const Font k%s = { %d, kGlyph%s, kBits%s };\n" % (name, h, name, name))


def paint(save):
    write_font()
    c, canvas = racer_skin.marks(), Image.new("RGB", CANVAS[2:], (11, 14, 20))
    for y in range(CANVAS[3]):
        canvas.putpixel((0, y), c["L_B" if y & 1 else "L_A"])
        canvas.putpixel((CANVAS[2] - 1, y), c["R_B" if y & 1 else "R_A"])
    save(canvas, "lv_canvas.png")
    frames.paint(save)


def layout(k, n):
    def key(name, picture, rect, param, ident=1, group=1):
        return k.entry(name, "Button", {"version": 2, "onImage": "lv_%s_on.png" % picture, "offImage": "lv_%s_off.png" % picture, "buttonId": ident, "numButtonsInGroup": group,
                                        "handleName": "Data", "gestureBehaviour": "Instant"}, rect, param)

    def finger(rect, param, way):
        return k.device.finger(k, rect, param, way)
    e = [k.picture("page", "lv_page%d.png" % n, (0, 0, 1280, 628)), k.picture("canvas", "lv_canvas.png", CANVAS)]
    for i, p in enumerate((k.VOLUME, SPEED, {5: PLAYERS, 4: STYLE}.get(n))):                    # as the Q-Links
        if p is not None:
            e.append(k.device.control(k, frames.CONTROL[n], frames.place(n, i), p))
    does = {"menu": (k.menu.PAGE, 0, k.menu.COUNT), "help": (k.help_cards.ASK, n, k.menu.COUNT), "start": (RUN,), "music": (MUSIC,), "wide": (MUSIC,), "learn": (LEARN,)}
    for name in frames.keys_of(n):                                                              # Break Beat Box and Duo: any pad will do, so nothing to learn
        x, w = frames.KEYS[name]
        e.append(key(name, "%s%d" % (name, n), (x, frames.BY, w, frames.BH), *does[name]))
    if n == 4:                                                                                  # value 0 = not asked yet: neither is lit
        e += [key(name, name, frames.ASK[name], CONTROL, i + 1, 3) for i, name in enumerate(("qlink", "pads"))]
    x, y, w, h = CANVAS
    if n == 5:
        e += [finger((x, y, w // 2, h), FINGER_L, "Vertical"), finger((x + w // 2, y, w // 2, h), FINGER_R, "Vertical")]
    elif n != 6:
        e.append(finger(CANVAS, FINGER_L, "Vertical" if n == 2 else "Horizontal"))
    return e
