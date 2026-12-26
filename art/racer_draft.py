#!/usr/bin/env python3
"""Draft of the racing game (page picture + moving GIF): python racer_draft.py OUTDIR

The road is made of finished pictures: CURVES bends x PHASES steps of movement, drawn at half size.
The GIF uses only these pictures, so it shows the movement the MPC would show.
"""
import math
import os
import random
import sys

from PIL import Image, ImageDraw, ImageFilter

from breakout_draft import FH, FW, FX, FY, RAINBOW, S, font, gradient, mix, pill, sc, text

W, H = 1280, 628
HORIZON = 214
ROAD_H = FH - HORIZON
CURVES, PHASES = 17, 8                  # bends from full left to full right; steps in one period of stripes and palms
BEND = 470                              # how far the horizon end of the road moves in the sharpest bend
HALF = 430                              # half width of the road at the lower edge
PANEL, SLOT, EDGE, HEAD = (28, 14, 60), (54, 26, 100), (255, 120, 190), (255, 200, 225)
CAR_Y = 392


def centre(t, curve):
    """Middle of the road; t = 0 at the horizon, 1 at the lower edge; curve -1 .. 1"""
    return FW / 2 + curve * BEND * (1 - t) ** 2.2


def palm(d, x, y, s, q):
    """x, y = foot, s = size (1 = in front), q = pixels per unit"""
    p = lambda a, b: (int((x + a * s) * q), int((y + b * s) * q))
    lean = 26
    d.line([p(0, 0), p(lean * 0.35, -120), p(lean, -250)], fill=(122, 76, 48), width=max(1, int(17 * s * q)), joint="curve")
    d.line([p(4, 0), p(lean * 0.35 + 4, -120), p(lean + 3, -250)], fill=(168, 112, 66), width=max(1, int(6 * s * q)))
    for a, length, c in ((200, 120, 0), (165, 128, 1), (235, 92, 0), (340, 120, 1), (15, 126, 0), (305, 92, 1), (270, 74, 0)):
        r = math.radians(a)
        tip = (lean + math.cos(r) * length, -250 + math.sin(r) * length * 0.55 + 34)
        mid = (lean + math.cos(r) * length * 0.55, -250 + math.sin(r) * length * 0.55 - 18)
        d.polygon([p(lean, -258), p(*mid), p(*tip), p(mid[0] - 2, mid[1] + 24), p(lean, -240)], fill=((26, 128, 72), (44, 170, 84))[c])


def road(curve, phase, q=0.5):
    """One finished picture of sand, road and palms; q = scale. Transparent above the horizon."""
    w, top = int(FW * q), 130               # palms reach above the horizon
    img = Image.new("RGBA", (w, int((ROAD_H + top) * q)), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for row in range(int(ROAD_H * q)):
        t = (row + 0.5) / (ROAD_H * q)
        y = row + int(top * q)
        z = 1 / (t + 0.035)
        k = (z * 1.15 + phase / PHASES * 2) % 2 < 1
        far = max(0.0, 1 - t * 5)
        haze = lambda c: mix(c, (255, 176, 140), far * 0.6)
        c, hw = centre(t, curve) * q, (HALF * t + 9) * q
        d.line([0, y, w, y], fill=haze((244, 200, 120) if k else (230, 180, 100)))
        d.line([c - hw * 1.13, y, c + hw * 1.13, y], fill=haze((236, 60, 66) if k else (250, 246, 240)))
        d.line([c - hw, y, c + hw, y], fill=haze((104, 104, 120) if k else (96, 96, 112)))
        if k:
            for lane in (-1 / 3, 1 / 3):
                m = c + lane * hw
                d.line([m - hw * 0.014, y, m + hw * 0.014, y], fill=haze((250, 246, 240)))
    # palms: one pair for every period, so that they repeat with the stripes
    found = []
    for n in range(14):
        z = 1.05 + (n + 1 - phase / PHASES) * 2 / 1.15
        t = 1 / z - 0.035
        if 0.03 < t < 1.25:
            found.append((t, n))
    for t, n in found:
        for side in (-1, 1):
            x = centre(min(t, 1), curve) + side * (HALF * t + 9) * 1.42
            palm(d, x, top + t * ROAD_H, t * 0.95, q)
    return img


def backdrop(hills=True):
    img = gradient(FW * S, HORIZON * S, [(46, 40, 150), (214, 70, 150), (255, 150, 90), (255, 214, 130)])
    d = ImageDraw.Draw(img)
    cx, cy, r = 640, 168, 74
    d.ellipse(sc(cx - r, cy - r, cx + r, cy + r), fill=(255, 238, 150))
    for y, h in ((150, 3), (166, 5), (183, 7), (202, 9)):
        d.rectangle(sc(cx - r, y, cx + r, y + h), fill=(255, 172, 104))
    rnd = random.Random(5)
    for x, y, w in ((120, 62, 170), (330, 104, 120), (770, 52, 190)):
        for k in range(6):
            a, b = x + k * w / 6, y - rnd.random() * 14
            d.ellipse(sc(a, b, a + w / 3, b + 20), fill=(255, 196, 190))
    pts = [(0, HORIZON)] + [(x, 178 - 34 * abs(math.sin(x / FW * 4 * math.pi)) - 15 * math.sin(x / FW * 10 * math.pi)) for x in range(0, FW + 1, 10)] + [(FW, HORIZON)]
    if hills:
        d.polygon([(int(a * S), int(b * S)) for a, b in pts], fill=(120, 62, 140))
    d.rectangle(sc(0, 200, FW, HORIZON), fill=(70, 130, 205))
    for k in range(60):
        x, y = rnd.random() * FW, 202 + rnd.random() * 10
        d.line(sc(x, y, x + 14, y), fill=(190, 220, 250), width=S)
    return img.resize((FW, HORIZON), Image.LANCZOS)


def car(w, body, player=False, turn=0):
    """A car from behind, w pixels wide"""
    q, h = w / 200 * S, 116
    img = Image.new("RGBA", (int(220 * q), int((h + 12) * q)), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    b = lambda *v: [int(x * q) for x in v]
    dark, light = mix(body, (0, 0, 0), 0.45), mix(body, (255, 255, 255), 0.35)
    d.ellipse(b(4, 92, 216, 126), fill=(20, 10, 30, 120))
    for x in (14, 168):
        d.rounded_rectangle(b(x, 70, x + 38, 120), int(8 * q), fill=(24, 22, 30))
    s = turn * 9
    if player:                              # open, two people
        d.polygon(b(56 + s, 34, 164 + s, 34, 178, 56, 42, 56), fill=(60, 40, 60))
        for x, hair in ((82, (92, 52, 26)), (138, (250, 208, 90))):
            d.ellipse(b(x - 13 + s, 8, x + 13 + s, 38), fill=hair)
            d.rounded_rectangle(b(x - 19 + s * 0.6, 34, x + 19 + s * 0.6, 60), int(8 * q), fill=(250, 250, 250) if x < 100 else (90, 200, 230))
    else:
        d.polygon(b(62, 16, 158, 16, 180, 56, 40, 56), fill=dark)
        d.polygon(b(68, 22, 152, 22, 168, 52, 52, 52), fill=(120, 190, 225))
    d.rounded_rectangle(b(10, 50, 210, 104), int(14 * q), fill=dark)
    d.rounded_rectangle(b(12, 50, 208, 92), int(13 * q), fill=body)
    d.rounded_rectangle(b(20, 53, 200, 60), int(4 * q), fill=light)
    d.rectangle(b(24, 68, 196, 86), fill=(40, 20, 34))
    for x in (28, 152):
        d.rounded_rectangle(b(x, 70, x + 40, 84), int(4 * q), fill=(255, 70, 60))
        d.rounded_rectangle(b(x + (4 if x > 100 else 24), 72, x + (16 if x > 100 else 36), 82), int(3 * q), fill=(255, 190, 70))
    d.rounded_rectangle(b(88, 69, 132, 85), int(3 * q), fill=(250, 240, 170))
    for x in (60, 146):
        d.ellipse(b(x, 96, x + 14, 107), fill=(150, 150, 165))
    return img.resize((int(img.width / S), int(img.height / S)), Image.LANCZOS)


def put_car(img, sprite, x, y):
    img.alpha_composite(sprite, (int(x - sprite.width / 2), int(y - sprite.height)))


def field(sky, films, curve_i, phase, me, others, shift):
    img = Image.new("RGBA", (FW, FH))
    img.paste(sky, (-shift % FW, 0))
    img.paste(sky, (-shift % FW - FW, 0))
    r = films[curve_i][phase]
    img.alpha_composite(r, (0, FH - r.height))
    curve = curve_i / (CURVES - 1) * 2 - 1
    for z, lane, col in sorted(others, reverse=True):
        t = 1 / z
        if 0.04 < t < 1.05:
            w = max(14, int(205 * t))
            put_car(img, car(w, col), centre(t, curve) + lane * HALF * t, HORIZON + t * ROAD_H)
    put_car(img, me[0], me[1], FH - 14)
    return img


def page(view, speed, gas, time, score, stage):
    img = Image.new("RGB", (W * S, H * S), PANEL)
    d = ImageDraw.Draw(img)
    d.rounded_rectangle(sc(FX - 4, FY - 4, FX + FW + 4, FY + FH + 4), 6 * S, fill=EDGE)
    img.paste(view.convert("RGB").resize((FW * S, FH * S), Image.BICUBIC), sc(FX, FY))

    def slot(x, y, w, h):
        d.rounded_rectangle(sc(x, y, x + w, y + h), 12 * S, fill=SLOT, outline=EDGE, width=2 * S)
    # speedometer
    slot(1024, 8, 246, 214)
    cx, cy = 1147, 126
    d.arc(sc(cx - 92, cy - 92, cx + 92, cy + 92), 150, 390, fill=PANEL, width=16 * S)
    n = 48
    for k in range(int(n * speed / 300)):
        d.arc(sc(cx - 92, cy - 92, cx + 92, cy + 92), 150 + k * 240 / n, 150 + (k + 0.75) * 240 / n,
              fill=mix((70, 230, 120), (255, 60, 70), min(1, k / n * 1.15)), width=16 * S)
    text(d, cx, cy - 6, str(speed), 62, (255, 255, 255), style="Black")
    text(d, cx, cy + 40, "KM/H", 22, HEAD, style="SemiBold")
    # pedal
    slot(1024, 230, 246, 82)
    text(d, 1042, 271, "GAS", 26, HEAD, "lm", "SemiBold")
    d.rounded_rectangle(sc(1112, 258, 1254, 284), 10 * S, fill=PANEL)
    d.rounded_rectangle(sc(1112, 258, 1112 + 142 * gas, 284), 10 * S, fill=(70, 230, 120))
    # gear and the knobs; the steering is the lowest Q-Link of the column
    slot(1024, 320, 246, 98)
    d.arc(sc(1042, 337, 1106, 401), 135, 405, fill=PANEL, width=8 * S)
    d.arc(sc(1042, 337, 1106, 401), 135, 285, fill=RAINBOW[4], width=8 * S)
    text(d, 1122, 352, "TRAFFIC", 21, HEAD, "lm", "SemiBold")
    text(d, 1122, 386, "NORMAL", 25, (255, 255, 255), "lm", "SemiBold")
    slot(1024, 426, 246, 102)
    d.ellipse(sc(1038, 440, 1112, 514), outline=(255, 214, 40), width=8 * S)
    for a in (100, 220, 340):
        r = math.radians(a)
        d.line(sc(1075, 477, 1075 + 30 * math.cos(r), 477 + 30 * math.sin(r)), fill=(255, 214, 40), width=7 * S)
    text(d, 1126, 460, "STEERING", 21, HEAD, "lm", "SemiBold")
    text(d, 1126, 494, "RIGHT 18", 25, (255, 255, 255), "lm", "SemiBold")
    # bottom
    pill(img, 10, 540, 190, 80, (255, 178, 40), 14)
    text(d, 105, 579, "PAUSE", 38, (60, 20, 10), style="Black")
    for x, w, name, value, col in ((212, 150, "TIME", time, (255, 214, 40)), (374, 226, "SCORE", score, (255, 255, 255)), (612, 226, "BEST", "184200", (90, 240, 255))):
        slot(x, 540, w, 80)
        text(d, x + w / 2, 556, name, 18, HEAD, style="SemiBold")
        text(d, x + w / 2, 592, value, 42, col, style="Black")
    slot(850, 540, 420, 80)
    text(d, 1060, 556, "STAGE  " + stage, 18, HEAD, style="SemiBold")
    d.rounded_rectangle(sc(874, 586, 1246, 600), 7 * S, fill=PANEL)
    d.rounded_rectangle(sc(874, 586, 1090, 600), 7 * S, fill=(255, 120, 60))
    d.ellipse(sc(1078, 580, 1104, 606), fill=(255, 255, 255))
    return img.resize((W, H), Image.LANCZOS)


def main(out):
    os.makedirs(out, exist_ok=True)
    sky = backdrop().convert("RGBA")
    films = [[road(c / (CURVES - 1) * 2 - 1, p).resize((FW, ROAD_H + 130), Image.BILINEAR) for p in range(PHASES)] for c in range(CURVES)]
    me = {t: car(214, (232, 32, 44), True, t) for t in (-1, 0, 1)}
    cars = [[7.0, -0.36, (255, 206, 50)], [3.1, 0.38, (60, 130, 255)], [14.0, 0.05, (250, 250, 250)]]
    view = field(sky, films, 12, 3, (me[1], 455), cars, 90)
    page(view, 218, 0.8, "42", "052300", "2  COAST ROAD").save(os.path.join(out, "Rennspiel Entwurf.png"))

    frames, distance, bend, shift, x = [], 0.0, 0.0, 0.0, 500.0
    for n in range(150):                    # 6 seconds, 25 pictures a second
        want = math.sin(n / 150 * 2 * math.pi) * 0.95
        bend += (want - bend) * 0.12
        distance += 0.36
        shift += bend * 5
        x += (500 - bend * 95 - x) * 0.08
        for c in cars:
            c[0] -= 0.11
            if c[0] < 0.95:
                c[0], c[1] = 15.0, random.Random(n).choice((-0.42, 0.0, 0.42))
        turn = -1 if bend < -0.35 else 1 if bend > 0.35 else 0
        i = round((bend + 1) / 2 * (CURVES - 1))
        frames.append(field(sky, films, i, int(distance / 2 * PHASES) % PHASES, (me[turn], x), cars, int(shift)).convert("RGB").resize((640, 333), Image.BILINEAR))
    pal = frames[0].quantize(200, method=Image.Quantize.MEDIANCUT)
    frames = [f.quantize(palette=pal, dither=Image.Dither.NONE) for f in frames]
    frames[0].save(os.path.join(out, "Rennspiel Bewegung.gif"), save_all=True, append_images=frames[1:], duration=40, loop=0)
    frames[30].convert("RGB").save(os.path.join(sys.argv[2] if len(sys.argv) > 2 else out, "frame30.png"))
    print("road pictures: %d, %.0f MB decoded at half size" % (CURVES * PHASES, CURVES * PHASES * FW / 2 * (ROAD_H + 130) / 2 * 4 / 2 ** 20))


if __name__ == "__main__":
    main(sys.argv[1])
