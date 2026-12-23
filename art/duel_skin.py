"""The page BREAK BEAT BOX DUO, Break Beat Box Duo: pictures and layout. Called by make_skin.py; the drawing tools come from
breakout_draft.py and breakout_skin.py, balls, blocks, dots and extras are those of the page BREAK BEAT BOX.

The numbers must match src/VintageGames.cpp and src/duel_game.h.
"""
from PIL import Image, ImageDraw

from breakout_skin import FRAMES, INNER, PIECE, PIECES
from breakout_draft import BH, BW, EDGE, FH, FW, FX, FY, S, glow, pill, sc, text
import breakout_extras as extras
import device_skin as device
from breakout_skin import T, film, small, sprite
from breakout_skin import HALF         # a parameter that is always 0.5

FIRST = 303                             # first parameter of this page
SOURCE0, SPEED, WIN, EXTRAS_ON, KNOB0 = FIRST, FIRST + 2, FIRST + 3, FIRST + 4, FIRST + 5
RUN = KNOB0 + 10
ASK0, SCORE0, LAST, MESSAGE, PAD0, SIZE0, BALL0 = RUN + 1, RUN + 3, RUN + 5, RUN + 6, RUN + 7, RUN + 9, RUN + 11
DOT0 = BALL0 + 6
CAP0 = DOT0 + 10
CELL0 = CAP0 + 8
COLS, ROWS, CELL_X = 5, 10, 405
CHOICES = {SOURCE0 + p: ["Q-Link %d" % n for n in range(1, 9)] + ["Mod Wheel", "Touch Strip", "Finger Left", "Finger Right"] for p in range(2)}
CHOICES.update({SPEED: ["Slow", "Normal", "Fast", "Turbo"], WIN: ["25 Points", "50 Points", "100 Points"], EXTRAS_ON: ["Off", "On"], RUN: ["Off", "On"]})
CHOICES.update({p: ["Off", "On"] for p in (ASK0, ASK0 + 1)})
CHOICES.update({p: ["Normal", "Big"] for p in (SIZE0, SIZE0 + 1)})
RED, BLUE, WHITE, GOLD = (255, 70, 60), (50, 150, 255), (255, 255, 255), (255, 214, 40)
PLAYER = (RED, BLUE)
PAD_X, PAD_W = -100, 1200               # the XY pads reach beyond the field on both sides
PADDLE_X, HEIGHTS = (45, 955), (116, 186)
EXTRAS = ("big", "three", "slow", "points")
MSG = (560, 146)
HOW = "Turn a Q-Link, move the mod wheel,", "stroke the touch strip or drag on the field"
MESSAGES = [None, (GOLD, "TAP START", "or tap a player to choose a control", ""), (GOLD, "HIT ANY PAD", "to start", ""), (GOLD, "PAUSE", "hit any pad", ""),
            (RED, "PLAYER 1 WINS!", "hit any pad to play again", ""), (BLUE, "PLAYER 2 WINS!", "hit any pad to play again", ""),
            (RED, "PLAYER 1: YOUR CONTROL?", *HOW), (BLUE, "PLAYER 2: YOUR CONTROL?", *HOW)]
BOX, BOX_Y = (246, 104), (8, 118)
# Covers for the parked pucks, cut so that they fit the Q-Link rectangles
SIDE = [(0, 0, 10, 535), (1010, 0, 9, 535), (1019, 3, 256, 220), (1019, 223, 256, 312)]


def paint(save):
    p = device.page("duo")
    ship = p.done().convert("RGBA")
    p.img.paste(extras.field(0).crop(sc(0, EDGE, FW, FH - EDGE)), sc(FX, FY + EDGE))
    glow(p.img, (FX, FY + 20, FX + 5, FY + FH - 20), RED, 7, 0.9, "rectangle")
    glow(p.img, (FX + FW - 5, FY + 20, FX + FW, FY + FH - 20), BLUE, 7, 0.9, "rectangle")
    page = p.done().convert("RGBA")
    for x in (0, FX + FW):
        page.paste(ship.crop((x, 0, x + (FX if x == 0 else 1280 - x), 628)), (x, 0))
    save(page, "du_page.png")
    for i, (x, y, w, h) in enumerate(SIDE):
        save(ship.crop((x, y, x + w, y + h)), "du_side%d.png" % i)

    for p in range(2):
        for size, h in enumerate(HEIGHTS):
            def paddle(i, p=p, h=h):
                pill(i, 0, 0, 26, h, PLAYER[p], 12)
                pill(i, 0, 24, 26, h - 48, (205, 216, 236), 3)
                pill(i, 7, 40, 12, h - 80, (GOLD, (150, 250, 255))[p], 5)
            look = sprite(26, h, paddle)
            for q in range(PIECES):                 # as on the page BREAK BEAT BOX, but frame 0 = bottom
                strip = Image.new("RGBA", (26, PIECE * FRAMES), (0, 0, 0, 0))
                for i in range(FRAMES):
                    top = round((FRAMES - 1 - i) * (INNER - h) / (FRAMES - 1)) - q * PIECE
                    if top + h > 0 and top < PIECE:
                        strip.paste(look.crop((0, max(0, -top), 26, min(h, PIECE - top))), (0, i * PIECE + max(0, top)))
                save(strip, "du_pad%d%d_%d.png" % (p, size, q))

        def waiting(i, p=p):
            d = ImageDraw.Draw(i)
            d.rounded_rectangle(sc(5, 3, BOX[0] - 2, BOX[1] - 3), 12 * S, fill=(12, 18, 30), outline=PLAYER[p], width=5 * S)
            text(d, 125, 24, "PLAYER %d" % (p + 1), 23, PLAYER[p], style="Black")
            text(d, 125, 52, "WAITING ...", 29, GOLD, style="Black")
            text(d, 125, 82, "move it now", 19, device.ICE, style="SemiBold")
        save(sprite(*BOX, waiting), "du_ask%d.png" % p)
    save(Image.new("RGBA", BOX, (0, 0, 0, 0)), "du_clear.png")
    for k, name in enumerate(EXTRAS):
        save(sprite(68, 34, lambda i, name=name: extras.capsule(i, 0, 0, name)), "du_cap%d.png" % k)

    def last(p):
        return sprite(154, 36, lambda i: text(ImageDraw.Draw(i), 77, 17, "PLAYER %d" % (p + 1), 28, PLAYER[p], style="Black"))
    film([None, last(0), last(1)], 154, 36, save, "du_last.png")

    def message(m):
        def draw(i):
            d = ImageDraw.Draw(i)
            d.rounded_rectangle(sc(1, 1, MSG[0] - 2, MSG[1] - 2), 16 * S, fill=(14, 16, 48), outline=m[0], width=3 * S)
            two = bool(m[3])
            text(d, MSG[0] / 2, 38 if two else 52, m[1], 38 if two else 46, m[0], style="Black")
            text(d, MSG[0] / 2, 82 if two else 100, m[2], 24, WHITE, style="SemiBold")
            text(d, MSG[0] / 2, 112, m[3], 24, WHITE, style="SemiBold")
        return sprite(*MSG, draw)
    film([m and message(m) for m in MESSAGES], *MSG, save, "du_message.png")


def layout(k):
    def only(entry, value, count, param):
        entry["bounds"]["version"] = 2
        entry["bounds"]["additionalInvalidatingHandles"] = ["IndexedEnabling/%d/%d/Parameter %d" % (value, count, param)]
        return entry

    def value(name, param, size, colour, rect, right=False):
        e = k.label(name, "Value", size, colour, rect)
        style = e["componentData"]["data"]["textStyle"]
        style["justification"] = "right verticallyCentred" if right else "horizontallyCentred verticallyCentred"
        style["font"]["style"] = "Bold"
        e["handle remapping"]["map"] = [{"key": "Data", "value": "Parameter %d" % param}]
        return e

    def puck(name, image, x, y, rect=(FX + PAD_X, FY, PAD_W, FH)):
        return k.entry(name, "XYPad", {"version": 1, "xPositionHandle": "Parameter %d" % x, "yPositionHandle": "Parameter %d" % y,
                                       "image": image}, rect)

    e = [k.picture("page", "du_page.png", (0, 0, 1280, 628))]
    for r in range(ROWS):
        for c in range(COLS):
            e.append(k.film("block", "bo_block.png", 14, CELL0 + r * COLS + c, (FX + CELL_X + c * BW, FY + EDGE + r * BH, BW, BH)))
    e += [puck("dot", "bo_dot.png", DOT0 + 2 * i, DOT0 + 2 * i + 1) for i in range(5)]
    for p in range(2):
        for size in range(2):
            for q in range(PIECES):
                e.append(only(k.film("paddle", "du_pad%d%d_%d.png" % (p, size, q), FRAMES, PAD0 + p, (FX + PADDLE_X[p] - 13, FY + EDGE + q * PIECE, 26, PIECE)),
                              size, 2, SIZE0 + p))
    e += [puck("extra", "du_cap%d.png" % i, CAP0 + 2 * i, CAP0 + 2 * i + 1) for i in range(4)]
    e += [puck("ball", "bo_ball.png", BALL0 + 2 * i, BALL0 + 2 * i + 1) for i in range(3)]
    e += [k.picture("side", "du_side%d.png" % i, rect) for i, rect in enumerate(SIDE)]
    e.append(k.film("message", "du_message.png", len(MESSAGES), MESSAGE, (FX + (FW - MSG[0]) // 2, FY + 187, *MSG)))
    # Invisible knobs over both halves: a finger can move a paddle, and it never reaches the pucks
    for i in range(2):
        e.append(device.finger(k, (FX + i * FW // 2, FY, FW // 2, FH), KNOB0 + 8 + i))
    for p in range(2):
        e.append(value("control", SOURCE0 + p, 26, device.hexed(device.ICE), (1042, BOX_Y[p] + 36, 214, 34)))
        e.append(k.entry("choose", "Button", {"version": 2, "onImage": "du_ask%d.png" % p, "offImage": "du_clear.png", "buttonId": 1,
                                              "numButtonsInGroup": 1, "handleName": "Data", "gestureBehaviour": "Instant"},
                         (1024, BOX_Y[p], *BOX), ASK0 + p, focus="Yes"))
    e += device.buttons(k, "ship", RUN)
    for p, x in enumerate((450, 1084)):
        e.append(value("score", SCORE0 + p, 50, "fff0faff", (x, 553, 168, 56)))
    e.append(k.film("last", "du_last.png", 3, LAST, (664, 572, 154, 36)))
    e.append(device.control(k, "ship tall", (1024, 228), SPEED))
    e.append(device.control(k, "ship tall", (1024, 338), WIN))
    e.append(device.control(k, "ship extras", (1024, 448), EXTRAS_ON))
    return e
