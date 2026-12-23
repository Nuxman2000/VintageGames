"""The page COAST RUN: pictures and layout. Called by make_skin.py; road and cars are drawn by racer_draft.py.

The numbers must match src/VintageGames.cpp and src/racer_game.h.
"""
from PIL import Image, ImageDraw

from breakout_draft import FH, FW, FX, FY, S, sc, text
from breakout_skin import film, small, sprite
import device_skin as device
import racer_scenes as scenes
from racer_draft import HORIZON, ROAD_H, car

FIRST = 182                             # first parameter of this page
BEST, STEER, TRAFFIC, MODE, RUN, SCORE, TIME, STAGE, SPEED, PEDAL, WAY, MESSAGE, ROAD0 = range(FIRST, FIRST + 13)
HILLS = ROAD0 + 6
CAR_X, CAR_Y, LOOK, CAR0 = range(HILLS + 1, HILLS + 5)
SIZES = (8, 11, 16, 23, 33, 48, 69, 99, 141)
COLOURS = ((255, 206, 50), (60, 130, 255), (250, 250, 250))
LOOKS = len(SIZES) * len(COLOURS) + 1
STRIP_NO, DETAIL = CAR0 + 9, CAR0 + 10
SCENE, GATE_X, GATE_Y, GATE = range(DETAIL + 1, DETAIL + 5)
SCENES, GATES = 3, 24                   # landscapes; sizes of the banners
OWN = 150
BENDS, STEPS, STRIP, ROADS = 17, 8, 23, 6
HILL_Y, HILL_H, HILL_STEPS = 128, 72, 125
PAD_TOP, PAD_H = 204, 316
MSG = (420, 110)
MESSAGES = [None, ("HIT ANY PAD", "keep it down: that is the gas"), ("PAUSE", "hit any pad"), ("CHECKPOINT!", "extra time"),
            ("TIME OVER", "hit any pad to drive again"), ("TAP START", "or turn the steering knob")]
CHOICES = {TRAFFIC: ["None", "Few", "Normal", "Heavy"], MODE: ["Direct", "Wheel"], RUN: ["Off", "On"],
           LOOK: ["Left", "Straight", "Right"], STRIP_NO: [str(n + 1) for n in range(ROADS * SCENES)], SCENE: ["Coast", "Country", "Winter"],
           GATE: [str(n) for n in range(2 * GATES + 1)], DETAIL: ["Full", "Half"]}
CHOICES.update({CAR0 + 3 * i + 2: [str(n) for n in range(LOOKS)] for i in range(3)})
DIGITS = 866                            # since 3.6.0: the digits of time, score, best, stage and speed
VIEW = (18, 64, 984, 458)               # what the machine leaves free of the field
CORNER = 16
CORNERS = [(x, y) for y in (VIEW[1], VIEW[1] + VIEW[3] - CORNER) for x in (VIEW[0], VIEW[0] + VIEW[2] - CORNER)]
STRIPS = [(FX, FY, FW, VIEW[1] - FY), (FX, VIEW[1], VIEW[0] - FX, VIEW[3]), (VIEW[0] + VIEW[2], VIEW[1], FX + FW - VIEW[0] - VIEW[2], VIEW[3]),
          (FX, VIEW[1] + VIEW[3], FW, FY + FH - VIEW[1] - VIEW[3])]


def paint(save):
    machine = device.page("arcade").done().convert("RGBA")
    save(machine, "ra_page.png")
    # its edges lie on the field; four strips and four round corners are lighter to draw than one large picture
    x0, y0, w, h = VIEW
    m = Image.new("L", (w * 4, h * 4), 255)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, w * 4 - 1, h * 4 - 1], CORNER * 4, fill=0)
    m = m.resize((w, h), Image.LANCZOS)
    dark = Image.new("RGBA", (w, h), (10, 8, 14, 255))
    dark.putalpha(m)
    for i, (x, y) in enumerate(CORNERS):
        save(dark.crop((x - x0, y - y0, x - x0 + CORNER, y - y0 + CORNER)), "ra_corner%d.png" % i)
    for i, (x, y, w, h) in enumerate(STRIPS):
        save(machine.crop((x, y, x + w, y + h)), "ra_edge%d.png" % i)

    for scene in range(SCENES):
        save(scenes.sky(scene).convert("RGBA"), "ra_sky%d.png" % scene)
        film([scenes.hills(scene, i, HILL_H, HILL_Y) for i in range(HILL_STEPS)], FW // 2, HILL_H // 2, save, "ra_hills%d.png" % scene)
        pictures = [scenes.road(scene, b / (BENDS - 1) * 2 - 1, s, STEPS) for b in range(BENDS) for s in range(STEPS)]
        w, h = pictures[0].size
        for i in range(ROADS):
            part = pictures[i * STRIP:(i + 1) * STRIP]
            film([None] + part + [None] * (STRIP - len(part)), w, h, save, "ra_road%d_%d.png" % (scene, i))
    for g in range(GATES):
        width = round(40 * 1.15 ** g)
        for n, word in enumerate(("START", "CHECKPOINT")):
            save(scenes.banner(width, word), "ra_gate%d_%d.png" % (n, g))

    for look in (-1, 0, 1):
        save(scenes.pixel(car(OWN, (232, 32, 44), True, look).rotate(-3 * look, Image.BICUBIC), 3), "ra_own%d.png" % (look + 1))
    for s, width in enumerate(SIZES):
        for c, colour in enumerate(COLOURS):
            save(scenes.pixel(car(width, colour), 1 if width < 20 else 2 if width < 60 else 3), "ra_car%d_%d.png" % (s, c))

    def message(m):
        if m is None:
            return None
        def draw(i):
            d = ImageDraw.Draw(i)
            d.rounded_rectangle(sc(1, 1, MSG[0] - 2, MSG[1] - 2), 16 * S, fill=(34, 14, 72), outline=(255, 214, 40), width=3 * S)
            text(d, MSG[0] / 2, 42, m[0], 44, (255, 214, 40), style="Black")
            text(d, MSG[0] / 2, 84, m[1], 23, (255, 255, 255), style="SemiBold")
        return sprite(MSG[0], MSG[1], draw)
    film([message(m) for m in MESSAGES], MSG[0], MSG[1], save, "ra_message.png")


def layout(k):
    def only(entry, *handles):
        entry["bounds"]["version"] = 2
        entry["bounds"]["additionalInvalidatingHandles"] = list(handles)
        return entry

    def puck(name, image, x, look, value, count, rect=(FX, FY + PAD_TOP, FW, PAD_H)):
        return only(k.entry(name, "XYPad", {"version": 1, "xPositionHandle": "Parameter %d" % x,
                                            "yPositionHandle": "Parameter %d" % (x + 1), "image": image},
                            rect), "IndexedEnabling/%d/%d/Parameter %d" % (value, count, look))

    e = [k.picture("page", "ra_page.png", (0, 0, 1280, 628))]
    for scene in range(SCENES):
        here = "IndexedEnabling/%d/%d/Parameter %d" % (scene, SCENES, SCENE)
        e.append(only(k.picture("sky", "ra_sky%d.png" % scene, (FX, FY, FW, HORIZON)), here))
        e.append(only(k.film("hills", "ra_hills%d.png" % scene, HILL_STEPS, HILLS, (FX, FY + HILL_Y, FW, HILL_H)), here))
    for n in range(ROADS * SCENES):
        scene, i = divmod(n, ROADS)
        e.append(only(k.film("road", "ra_road%d_%d.png" % (scene, i), STRIP + 1, ROAD0 + i, (FX, FY + HORIZON, FW, ROAD_H)),
                      "IndexedEnabling/%d/%d/Parameter %d" % (n, ROADS * SCENES, STRIP_NO)))
    for n in range(2 * GATES):
        e.append(puck("banner", "ra_gate%d_%d.png" % divmod(n, GATES), GATE_X, GATE, n + 1, 2 * GATES + 1, (FX, FY, FW, FH)))
    for i in range(3):
        for s in range(len(SIZES)):
            for c in range(len(COLOURS)):
                e.append(puck("car", "ra_car%d_%d.png" % (s, c), CAR0 + 3 * i, CAR0 + 3 * i + 2, 1 + s * len(COLOURS) + c, LOOKS))
    for look in range(3):
        e.append(puck("own car", "ra_own%d.png" % look, CAR_X, LOOK, look, 3))
    e += [k.picture("edge", "ra_edge%d.png" % i, rect) for i, rect in enumerate(STRIPS)]
    e += [k.picture("corner", "ra_corner%d.png" % i, (*at, CORNER, CORNER)) for i, at in enumerate(CORNERS)]
    e.append(k.film("message", "ra_message.png", len(MESSAGES), MESSAGE, (FX + (FW - MSG[0]) // 2, 76, MSG[0], MSG[1])))
    e.append(device.finger(k, (FX, FY + 300, FW, FH - 300), STEER, "Horizontal"))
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
