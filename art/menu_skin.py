"""The start page: a tile with an arcade machine for every game, in the manner of the tile on the Sounds page.

A plugin cannot open another page, so all games live on ONE page: "Page" (0 = this menu, 1-6 = a game) says which of
them is visible. A tile is a radio button for "Page", and MENU on the page of a game sets it back to 0.
"""
import math

from PIL import Image, ImageDraw

import arcade_tile as tile
import belt_skin as belt
from breakout_draft import S, mix, text
from breakout_skin import small

PAGE, KNOB0, MUSIC = 403, 404, 480       # as in VintageGames.cpp
COUNT = 7
CHOICES = {PAGE: ["Menu", "Scope Tennis", "Break Beat Box", "Coast Run", "Beat Belt", "Break Beat Box Duo", "Pinball"]}
TW, TH = 404, 254
Z = 2                                   # the tiles are drawn twice as large
YELLOW, PINK, CYAN, NIGHT, WHITE = tile.YELLOW, tile.PINK, tile.CYAN, tile.NIGHT, (255, 255, 255)
RED, GREEN, BLUE = (255, 62, 78), (80, 220, 100), (62, 118, 255)


def screen(draw):
    img = Image.new("RGB", (260, 260), (16, 10, 60))
    draw(ImageDraw.Draw(img))
    return img


def pong(d):
    d.rectangle([0, 0, 260, 260], fill=(10, 14, 16))
    for y in range(6, 260, 34):
        d.rectangle([124, y, 136, y + 18], fill=(110, 130, 120))
    d.rectangle([20, 40, 42, 130], fill=WHITE)
    d.rectangle([218, 120, 240, 210], fill=WHITE)
    d.rectangle([160, 90, 184, 114], fill=GREEN)


def duo(d):
    for row in range(7):
        for n in range(2):
            d.rectangle([98 + n * 34, 14 + row * 34, 128 + n * 34, 42 + row * 34], fill=(RED, (255, 160, 40), YELLOW, GREEN, CYAN, BLUE, (168, 84, 255))[(row + n) % 7])
    d.rounded_rectangle([18, 50, 40, 140], 10, fill=RED)
    d.rounded_rectangle([220, 120, 242, 210], 10, fill=BLUE)
    d.ellipse([54, 130, 80, 156], fill=WHITE)


def coast(d):
    for y in range(120):
        d.line([0, y, 260, y], fill=mix((110, 40, 170), (255, 170, 80), y / 120))
    d.ellipse([150, 50, 230, 130], fill=YELLOW)
    d.rectangle([0, 112, 260, 134], fill=(30, 130, 200))
    d.rectangle([0, 134, 260, 260], fill=(240, 200, 120))
    d.polygon([(118, 134), (142, 134), (250, 260), (10, 260)], fill=(80, 80, 96))
    d.polygon([(128, 150), (132, 150), (138, 200), (122, 200)], fill=WHITE)
    d.polygon([(84, 226), (98, 196), (162, 196), (176, 226)], fill=RED)
    d.rectangle([76, 222, 184, 246], fill=(210, 20, 40))
    for x in (84, 152):
        d.rectangle([x, 240, x + 26, 258], fill=(20, 20, 26))
        d.rectangle([x, 226, x + 24, 234], fill=YELLOW)


def flipper(d):
    d.rectangle([0, 0, 260, 260], fill=(92, 26, 36))
    for k, c in enumerate(((164, 66, 34), (222, 112, 44), (240, 190, 92))):
        d.arc([20 + k * 18, 30 + k * 18, 240 - k * 18, 250 - k * 18], 180, 360, fill=mix((92, 26, 36), c, 0.6), width=14)
    d.ellipse([-90, -90, 90, 90], fill=(16, 12, 13), outline=(214, 208, 200), width=6)      # the record
    d.ellipse([-34, -34, 34, 34], fill=(222, 112, 44))
    d.line([(118, 8), (84, 60), (56, 74)], fill=(214, 208, 200), width=8, joint="curve")
    for x, y, c in ((130, 84, (178, 40, 34)), (204, 92, (128, 122, 52)), (166, 140, (222, 112, 44))):
        d.ellipse([x - 27, y - 27, x + 27, y + 27], fill=(206, 160, 84))
        d.ellipse([x - 20, y - 20, x + 20, y + 20], fill=c)
    d.line([(60, 200), (116, 234)], fill=(206, 60, 44), width=20)
    d.line([(200, 200), (144, 234)], fill=(206, 60, 44), width=20)
    d.ellipse([112, 168, 138, 194], fill=WHITE)


def belts():
    """A piece of the page itself, with a full sled"""
    img = belt.background().crop((402, 12, 722, 532)).resize((260, 422), Image.LANCZOS)
    top = img.crop((0, 0, 260, 150)).convert("RGBA")
    out = Image.new("RGBA", (260, 260))
    out.paste(top.resize((260, 164), Image.LANCZOS), (0, 0))
    out.paste(img.crop((0, 262, 260, 422)).resize((260, 96), Image.LANCZOS), (0, 164))
    for x, y, c in ((132, 52, 0), (182, 108, 3)):
        pad = belt.belt_pad(4, c)
        pad = pad.resize((pad.width * 5 // 4, pad.height * 5 // 4), Image.LANCZOS)
        out.alpha_composite(pad, (x - pad.width // 2, y - pad.height * 50 // 64))
    sled = belt.picture("sled0").convert("RGBA")
    out.alpha_composite(sled, (12, 208))
    for i, pile in enumerate(((2, 1, 1), (3, 1), (0, 3, 4))):
        for n, c in enumerate(pile):
            out.alpha_composite(belt.picture("pile%d" % c).convert("RGBA"), (130 + (i - 1) * 75 - 36, 186 - n * 15))
    return out.convert("RGB")


# page, two lines of the title, small line, screen, sign on the machine, colour turn of the background, colour of the edges
GAMES = [(1, "SCOPE", "TENNIS", "1-2 PLAYERS", pong, "SCOPE", 78, GREEN),
         (2, "BREAK", "BEAT BOX", "1 PLAYER", None, "BLOCKS", 0, YELLOW),
         (5, "BREAK BEAT", "BOX DUO", "2 PLAYERS", duo, "DUO", 215, CYAN),
         (3, "COAST", "RUN", "1 PLAYER", coast, "COAST", 150, (255, 150, 40)),
         (4, "BEAT", "BELT", "1 PLAYER", belts, "BELT", 118, (120, 230, 120)),
         (6, "PIN", "BALL", "LOUNGE 1978", flipper, "FLIPPER", 35, (255, 168, 60))]
PLACES = [(14 + n % 3 * 424, 98 + n // 3 * 265) for n in range(6)]


def turned(img, by):
    h, s, v = img.convert("HSV").split()
    return Image.merge("HSV", (h.point(lambda x: (x + by) % 256), s, v)).convert("RGBA")


def game_tile(game, lit):
    _, one, two, line, draw, sign, turn, edge = game
    w, h = TW * Z, TH * Z
    img = turned(tile.backdrop(w, h, 100 * Z, 127 * Z, 92 * Z), turn)
    img = tile.with_machine(img, 236 * Z, 98 * Z, 127 * Z, tile.machine(belts() if draw is belts else draw and screen(draw), sign, edge))
    size = lambda s: min(62, 330 / len(s)) * Z
    if two:
        tile.title(img, 286 * Z, 74 * Z, one, size(one), (WHITE, mix(edge, WHITE, 0.3)), 400 * Z)
        tile.title(img, 286 * Z, 136 * Z, two, size(two), ((255, 244, 150), (255, 150, 30)), 400 * Z)
    else:
        tile.title(img, 286 * Z, 104 * Z, one, 80 * Z, (WHITE, edge), 400 * Z)
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([204 * Z, 194 * Z, 372 * Z, 228 * Z], 17 * Z, fill=(20, 8, 46))
    text(d, 288 * Z / S, 210.5 * Z / S, line, 22 * Z / S, WHITE, style="Bold")
    if lit:
        img = Image.blend(img, Image.new("RGBA", img.size, WHITE + (255,)), 0.35)
        d = ImageDraw.Draw(img)
    d.rounded_rectangle([Z, Z, w - 1 - Z, h - 1 - Z], 14 * Z, outline=WHITE if lit else edge, width=3 * Z)
    mask = Image.new("L", (w, h), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, w - 1, h - 1], 15 * Z, fill=255)
    img.putalpha(mask)
    return img.resize((TW, TH), Image.LANCZOS)


def page_picture():
    w, h = 1280 * S, 628 * S
    img = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(img)
    for y in range(h):
        d.line([0, y, w, y], fill=mix((44, 14, 96), (14, 8, 40), y / h))
    img = img.convert("RGBA")
    tile.title(img, 640 * S, 42 * S, "VINTAGE GAMES", 58 * S, ((255, 244, 150), (255, 90, 140)), 1130 * S)
    return small(img.convert("RGB"), 1280, 628)


def paint(save):
    save(page_picture(), "me_page.png")
    for game in GAMES:
        for lit in (False, True):
            save(game_tile(game, lit), "me_game%d_%s.png" % (game[0], "on" if lit else "off"))


def layout(k):
    e = [k.picture("page", "me_page.png", (0, 0, 1280, 628))]
    for x, p in ((16, k.VOLUME), (1042, MUSIC)):
        e.append(k.entry("slot", "bo wide knob", {"version": 1, "handleName": "Data"}, (x, 9, 222, 80), p, focus="Yes"))
    for (page, *_), (x, y) in zip(GAMES, PLACES):
        e.append(k.entry("game", "Button", {"version": 2, "onImage": "me_game%d_on.png" % page, "offImage": "me_game%d_off.png" % page, "buttonId": page,
                                            "numButtonsInGroup": COUNT, "handleName": "Data", "gestureBehaviour": "Instant"}, (x, y, TW, TH), PAGE, focus="Yes"))
    return e
