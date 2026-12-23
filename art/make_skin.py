#!/usr/bin/env python3
"""Draws the pictures of Vintage Games and writes skins/ (TUI.json, Q-Links.json, PNGs).

build.py copies skins/ unchanged into "Plugin Skins". Run this after every change here:
    python "plugins/Vintage Games/art/make_skin.py"
    python tools/build.py "plugins/Vintage Games"
Needs Pillow. The numbers below must match src/VintageGames.cpp and src/pong_game.h.
"""
import os
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
OUT = os.path.normpath(os.path.join(HERE, "..", "skins"))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import breakout_skin as breakout  # noqa: E402
import device_skin as device  # noqa: E402
import help_skin as help_cards  # noqa: E402
import racer_skin as racer  # noqa: E402
import duel_skin as duel  # noqa: E402
import menu_skin as menu  # noqa: E402
import pinball_skin as pinball  # noqa: E402
import belt_skin as belt  # noqa: E402
import pinball_beat  # noqa: E402
import pinball_table  # noqa: E402
from gen_ui import dump_json, obj  # noqa: E402  (obj keeps the deliberate duplicate "version" keys)

# --- parameters, same order as in VintageGames.cpp
VOLUME, LEFT, PLAYERS, SPEED, RIGHT, LEVEL, GEAR, RATE, RUN = range(9)
BALL_X, BALL_Y, SHOW_L, SHOW_R, SCORE_L, SCORE_R, MESSAGE, COLUMN0 = range(9, 17)
WHEELS = COLUMN0 + 40
SEEN, FEEL = WHEELS + 1, WHEELS + 2
SEEN_TEXT = ["", "MOD", "BEND", "CC ?"]
CHOICES = {
    PLAYERS: ["1 Player", "2 Players", "Demo"],
    SPEED: ["Slow", "Normal", "Fast", "Turbo"],
    LEVEL: ["Easy", "Medium", "Hard"],
    GEAR: ["1x", "1.5x", "2x", "3x"],
    RATE: ["25 / s", "30 / s", "40 / s", "60 / s"],
    RUN: ["Off", "On"],
    WHEELS: ["Mod L Bend R", "Mod R Bend L", "Both Left", "Both Right", "Off"],
    FEEL: ["Fine", "Medium", "Direct"],
}
CHOICES.update(breakout.CHOICES)
CHOICES.update(racer.CHOICES)
CHOICES.update(help_cards.CHOICES)
CHOICES.update(duel.CHOICES)
CHOICES.update(menu.CHOICES)
CHOICES.update(pinball.CHOICES)
CHOICES.update(belt.CHOICES)

# --- the field on the tube: 1000 x 520 units of the game, smaller by the factor F
F = 0.892
FX, FY, FW, FH = 64, 36, 892, 464
BALL, PAD_W, PAD_H, PAD_X = 20, 22, 89, 21
PAD_FRAMES, PIECES, PIECE, HALO = 123, 8, 60, 8          # HALO: the glow around a paddle
WIN = 11
SCORE_W, SCORE_H, DOT = 160, 104, 16
MSG_W, MSG_H = 620, 84
DOT0 = 855                              # since 3.6.0: x and y of five dots behind the ball, then: are they visible
DOTS, TRAIL = 5, DOT0 + 10
CHOICES[TRAIL] = ["Off", "On"]
GLOW, CORE = (70, 220, 130), (150, 255, 190)
CLEAR = (0, 0, 0, 0)


def save(img, name):
    img.save(os.path.join(OUT, name), optimize=True)


# 3 x 5 block digits, as on the old machines
DIGITS = {0: "111101101101111", 1: "010010010010010", 2: "111001111100111", 3: "111001111001111", 4: "101101111001001",
          5: "111100111001111", 6: "111100111101111", 7: "111001001001001", 8: "111101111101111", 9: "111101111001111"}


def beam(p, draw):
    """Lines as the ray of the tube writes them"""
    p.shine(lambda d: draw(d, GLOW), 4, 2)
    p.shine(lambda d: draw(d, CORE), 1)


def score(value):
    def draw(d, c):
        z, text = device.Z, str(value)
        x = (SCORE_W - (len(text) * 4 - 1) * DOT) / 2
        for ch in text:
            for k, bit in enumerate(DIGITS[int(ch)]):
                if bit == "1":
                    cx, cy = x + k % 3 * DOT, 12 + k // 3 * DOT
                    d.rectangle([cx * z, cy * z, (cx + DOT) * z, (cy + DOT) * z], fill=c)
            x += 4 * DOT
    return device.light(SCORE_W, SCORE_H, lambda p: beam(p, draw))


MESSAGES = ["", "PRESS START OR HIT A PAD", "PAUSE", "LEFT WINS", "RIGHT WINS", "TAP START"]


def message(text):
    if not text:
        return None
    p = device.Pen(Image.new("RGB", (MSG_W, MSG_H), (2, 14, 10)))
    z, w = device.Z, p.font(40, "Bold").getlength(text) / device.Z
    x0, x1 = (MSG_W - w) / 2 - 24, (MSG_W + w) / 2 + 24
    p.shine(lambda d: d.rounded_rectangle([x0 * z, 6 * z, x1 * z, (MSG_H - 6) * z], 8 * z, outline=GLOW, width=3 * z), 3)
    p.shine(lambda d: d.text((MSG_W / 2 * z, (MSG_H / 2 - 1) * z), text, font=p.font(40, "Bold"), fill=CORE, anchor="mm"), 3)
    img = p.done().convert("RGBA")
    m = Image.new("L", img.size, 0)
    ImageDraw.Draw(m).rounded_rectangle([x0 - 4, 2, x1 + 4, MSG_H - 3], 11, fill=255)
    img.putalpha(m)
    return img


def paint():
    os.makedirs(OUT, exist_ok=True)
    # the oscilloscope: tube, dashed net
    p, z = device.page("scope"), device.Z
    hole = Image.new("L", (FW * z, FH * z), 0)
    ImageDraw.Draw(hole).rounded_rectangle([0, 0, FW * z - 1, FH * z - 1], 26 * z, fill=255)
    p.img.paste(device.tube(FW, FH), (FX * z, FY * z), hole)
    x = FX + FW / 2
    beam(p, lambda d, c: [d.rounded_rectangle([(x - 2.7) * z, y * z, (x + 2.7) * z, (y + 18) * z], 3 * z, fill=c) for y in range(FY + 12, FY + FH - 20, 36)])
    save(p.done().convert("RGBA"), "page.png")

    save(device.light(BALL + 16, BALL + 16, lambda p: p.shine(lambda d: d.ellipse([8 * z, 8 * z, (BALL + 8) * z, (BALL + 8) * z], fill=(210, 255, 225)), 4, 2)), "ball.png")
    save(device.light(20, 20, lambda p: p.shine(lambda d: d.ellipse([3 * z, 3 * z, 17 * z, 17 * z], fill=(34, 96, 62)), 2)), "dot.png")

    # one paddle, 123 positions, cut into eight strips so that no picture is too tall
    look = device.light(PAD_W + 2 * HALO, PAD_H + 2 * HALO, lambda p: beam(p, lambda d, c: d.rounded_rectangle([(HALO + 2) * z, HALO * z, (HALO + PAD_W - 2) * z, (HALO + PAD_H) * z], 3 * z, fill=c)))
    for q in range(PIECES):
        frames = []
        for i in range(PAD_FRAMES):
            top = round(i * (FH - PAD_H) / (PAD_FRAMES - 1)) - q * PIECE        # the first piece begins HALO above the field
            f = Image.new("RGBA", (look.width, PIECE), CLEAR)
            f.paste(look, (0, top))
            frames.append(f)
        device.film(frames, save, "paddle%d.png" % q)

    device.film([score(n) for n in range(WIN + 1)], save, "score.png")
    device.film([message(m) for m in MESSAGES], save, "message.png")

    def seen(text):
        return text and device.light(52, 22, lambda p: p.shine(lambda d: d.text((26 * z, 10 * z), text, font=p.font(17, "Black"), fill=device.GREEN, anchor="mm"), 2))
    device.film([seen(s) for s in SEEN_TEXT], save, "seen.png")
    save(Image.new("RGBA", (8, 16), CLEAR), "clear.png")


# --------------------------------------------------------------------------- TUI.json
NO_BG = {"version": 1, "focussed": {"version": 1, "colour": "0", "image": ""},
         "unfocussed": {"version": 1, "colour": "0", "image": ""}}


def entry(name, kind, data, rect, param=None, focus="No", when="Always"):
    remap = [] if param is None else [{"key": "Data", "value": "Parameter %d" % param}]
    return {"version": 2,
            "componentData": {"version": 1, "name": name, "type": kind, "data": data},
            "handle remapping": {"version": 1, "map": remap},
            "bounds": {"version": 1, "acceptsHWFocus": focus, "showWhenDataModelInvalid": "Show",
                       "whenVisible": when, "boundsType": "Absolute", "bounds": "%d %d %d %d" % tuple(rect)}}


def picture(name, image, rect):
    return entry(name, "Image", {"version": 2, "imageType": "Regular", "colour": "0", "image": image}, rect)


def film(name, image, frames, param, rect):
    return entry(name, "Image", {"version": 2, "imageType": "FilmStrip", "colour": "0", "image": image,
                                 "numFrames": frames, "handleName": "Data"}, rect, param)


def label(name, kind, size, colour, rect):
    style = {"version": 1, "font": {"version": 1, "name": "Titillium Web", "style": "SemiBold", "height": float(size)},
             "colour": colour, "justification": "left verticallyCentred", "case": "Upper Case"}
    return entry(name, "Label", {"version": 1, "textStyle": style, "type": kind, "handleName": "Data"}, rect)


def component(children, actions=(), ignore=False):
    return {"version": 2, "actions": list(actions), "backgroundData": NO_BG, "ignoreMousePresses": ignore,
            "disableCoarseDataWheel": False, "componentsData": children}


def action(on, handler, extra=""):
    return {"version": 1, "onAction": on, "handler": handler, "handleName": "Data", "additionalData": extra}


def slot(over):
    """Ring + name + value on the start page. Touch selects the Q-Links, a double tap opens the big editor."""
    w, h = 222, 80
    return component([
        picture("frame", "bo_slot_wide.png", (0, 0, w, h)),
        entry("focus", "Focus", {"version": 1, "backgroundColour": "19ffffff", "outlineColour": "ffffd628",
                                 "backgroundInset": 2.0, "outlineThickness": 2.0}, (0, 0, w, h), when="WhenFocussed"),
        entry("ring", "Knob", {"version": 3, "knobType": "FilmStrip", "filmStrip": "bo_knob.png", "numFrames": 64,
                               "invert": False, "dragOrientation": "Vertical", "handleName": "Data"}, (8, 4, 72, 72)),
        label("name", "Name", 22, "ffb8c4f0", (88, 6, w - 92, 32)),
        label("value", "Value", 23, "fff0f4f0", (88, 40, w - 92, 34)),
    ], [action("Mouse Down", "Q-Link"), action("Double Click", "Show Overlay", over), action("Enter Pressed", "Show Overlay", over)])


def overlay(kind):
    lost = [{"version": 1, "onAction": "Focus Lost", "handler": "Focus Lost", "handleName": "Focus Lost",
             "additionalData": ""}]
    if kind == "KnobOverlay":       # two "version" keys on purpose (docs/ui-reference.md 1.8)
        data = obj(("version", 2), ("version", 1), ("actions", lost), ("overlayType", "Knob With Header"),
                   ("scaleType", "Linear"), ("polarityType", "Unipolar"), ("showMinusSign", True), ("handleName", "Data"))
    else:
        data = obj(("version", 1), ("version", 1), ("actions", lost), ("withNumbers", False), ("handleName", "Data"))
    return component([entry("overlay", kind, data, (0, 0, 1280, 800), focus="Yes")], ignore=True)


def on_tube(x, y, w, h):
    """A place in units of the game, on the page"""
    return FX + x * F, FY + y * F, w, h


def page():
    e = [picture("page", "page.png", (0, 0, 1280, 628))]
    for param, x in ((SCORE_L, 365), (SCORE_R, 635)):
        e.append(film("score", "score.png", WIN + 1, param, on_tube(x - SCORE_W / 2 / F, 10, SCORE_W, SCORE_H)))
    for param, x in ((SHOW_L, FX + PAD_X), (SHOW_R, FX + FW - PAD_X - PAD_W)):
        for q in range(PIECES):
            e.append(film("paddle", "paddle%d.png" % q, PAD_FRAMES, param, (x - HALO, FY - HALO + q * PIECE, PAD_W + 2 * HALO, PIECE)))

    def puck(name, image, size, x):             # the pad is larger than the field by what the picture is larger than the ball
        o = (size - BALL) // 2
        return entry(name, "XYPad", {"version": 1, "xPositionHandle": "Parameter %d" % x, "yPositionHandle": "Parameter %d" % (x + 1), "image": image},
                     (FX - o, FY - o, FW + 2 * o, FH + 2 * o))
    for i in range(DOTS):
        dot = puck("dot", "dot.png", 20, DOT0 + 2 * i)
        dot["bounds"]["version"] = 2
        dot["bounds"]["additionalInvalidatingHandles"] = ["IndexedEnabling/1/2/Parameter %d" % TRAIL]
        e.append(dot)
    e.append(puck("ball", "ball.png", BALL + 16, BALL_X))
    e.append(film("message", "message.png", len(MESSAGES), MESSAGE, (FX + (FW - MSG_W) // 2, 340, MSG_W, MSG_H)))
    e += [device.finger(ME, (FX + i * FW // 2, FY, FW // 2, FH), param) for i, param in enumerate((LEFT, RIGHT))]
    e += device.buttons(ME, "scope", RUN)
    for i, (kind, p) in enumerate((("slider", LEFT), ("tall", PLAYERS), ("tall", SPEED), ("slider", RIGHT))):      # Q-Link column 1, from the top
        e.append(device.control(ME, "scope " + kind, (1024, 8 + i * 110), p))
    for i, p in enumerate((LEVEL, GEAR, RATE, VOLUME)):                                                              # column 2
        e.append(device.control(ME, "scope wide", (218 + i * 200, 540), p))
    e.append(device.control(ME, "scope last", (1024, 452), FEEL))
    e.append(device.control(ME, "scope last", (1024, 540), WHEELS))
    e.append(film("seen", "seen.png", len(SEEN_TEXT), SEEN, (1206, 550, 52, 22)))
    return e


def write(name, value):
    with open(os.path.join(OUT, name), "w", encoding="utf-8", newline="\n") as f:
        f.write(dump_json(value) + "\n")


def clean():
    """Takes away the pictures that no page uses any more"""
    with open(os.path.join(OUT, "TUI.json"), encoding="utf-8") as f:
        used = f.read()
    for name in os.listdir(OUT):
        if name.endswith(".png") and '"%s"' % name not in used:
            os.remove(os.path.join(OUT, name))


ME = sys.modules[__name__]


def main():
    paint()
    device.paint(save)
    breakout.paint(save)
    racer.paint(save)
    duel.paint(save)
    pinball.paint(save)
    belt.paint(save)
    menu.paint(save)
    help_cards.paint(save)
    pinball_table.write_header(os.path.join(HERE, "..", "src", "pinball_table.h"))
    pinball_beat.write_header(os.path.join(HERE, "..", "src", "beat_table.h"))
    # All games are on one page; "Page" says which of them is visible, 0 = the menu (see menu_skin.py)
    me = ME
    games = [(0, "game menu", menu.layout(me))]
    for n, name, entries in ((1, "pong", page()), (2, "breakout", breakout.layout(me)), (3, "coast", racer.layout(me)),
                             (5, "duo", duel.layout(me))):
        games.append((n, "game " + name, entries))
    games.append((4, "game belt", belt.layout(me, menu.COUNT)))         # the machine around the belts, the lounge
    games.append((6, "game pinball", pinball.layout(me)))
    games = [(n, key, entries + ([help_cards.layer(me, n)] if n else help_cards.asks(me, {g[0]: at for g, at in zip(menu.GAMES, menu.PLACES)}, menu.TW))) for n, key, entries in games]
    whole = []
    for n, key, _ in games:
        e = entry(key, key, {"version": 1, "handleName": "Data"}, (0, 0, 1280, 628))
        e["bounds"]["version"] = 2
        e["bounds"]["additionalInvalidatingHandles"] = ["IndexedEnabling/%d/%d/Parameter %d" % (n, menu.COUNT, menu.PAGE)]
        whole.append(e)
    tabs = [{"version": 1, "tabName": "GAMES", "fnKeyIndex": 0, "fnKeySubIndex": 0, "componentDefinition": component(whole), "qlinkBoundsData": []}]
    defs = [{"key": "knob overlay", "value": overlay("KnobOverlay")}, {"key": "menu overlay", "value": overlay("MenuOverlay")}]
    defs.append({"key": "bo wide knob", "value": slot("knob overlay")})
    defs += device.slots(me) + pinball.slots(me) + belt.slots(me)
    defs += [{"key": key, "value": component(entries)} for _, key, entries in games]
    write("TUI.json", {"pageData": {
        "version": 1,
        "componentDefinitions": {"version": 2, "importFiles": [], "localComponentDefinitions": defs},
        "replacementStrings": [{"key": "Parameter %d" % p, "value": v} for p, v in CHOICES.items()],
        "info": {"version": 1, "type": "CompleteDescription"},
        "tabs": tabs}})

    # The Q-Links turn 16 neutral parameters; the plugin hands them on to the game that is visible (kKnobs in VintageGames.cpp)
    qmap = {"Q-Link %d" % n: menu.KNOB0 + n - 1 for n in range(1, 17)}
    write("Q-Links.json", {
        "version": 4, "info": {"version": 1, "type": "CompleteDescription"},
        "Screen Mode Q-Links": {"version": 4, "map": [{"Tab": 1, "SubTab": 1, "Bank Direction": "Column", "Q-Links": qmap}]},
        "Program Mode Q-Links": qmap})
    clean()
    print("wrote", OUT)


if __name__ == "__main__":
    main()
