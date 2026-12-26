"""The start page: a tile with an arcade machine for every game, in the manner of the tile on the Sounds page.

A plugin cannot open another page, so all games live on ONE page: "Page" (0 = this menu, 1-7 = a game) says which of
them is visible. A tile is a radio button for "Page", and MENU on the page of a game sets it back to 0.
"""
import os

from PIL import Image, ImageDraw

import arcade_tile as tile
from breakout_draft import S, mix, text
from device_skin import HERE
from parts import small

PAGE, KNOB0, MUSIC = 403, 404, 480       # as in VintageGames.cpp
COUNT = 8
CHOICES = {PAGE: ["Menu", "Scope Tennis", "Break Beat Box", "Coast Run", "Beat Belt", "Break Beat Box Duo", "Pinball", "Astro Slay"]}
TW, TH = 308, 254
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


def live(name, x, y, size):
    """A piece of a real picture of the game (art/live, taken by test/livetest.cpp)"""
    return Image.open(os.path.join(HERE, "live", name + ".png")).convert("RGB").crop((x, y, x + size, y + size)).resize((260, 260), Image.LANCZOS)


# page, lines of the title, small line, screen, sign on the machine, colour turn of the background, colour of the edges
GAMES = [(1, ("SCOPE", "TENNIS"), "1-2 PLAYERS", pong, "SCOPE", 78, GREEN),
         (2, ("BREAK", "BEAT BOX"), "1 PLAYER", ("blocks", 60, 34, 470), "BLOCKS", 0, YELLOW),
         (5, ("BREAK", "BEAT BOX", "DUO"), "1-2 PLAYERS", ("duo", 380, 44, 440), "DUO", 215, CYAN),
         (3, ("COAST", "RUN"), "1 PLAYER", coast, "COAST", 150, (255, 150, 40)),
         (7, ("ASTRO", "SLAY"), "1 PLAYER", ("astro", 220, 100, 400), "ASTRO", 235, (120, 225, 255)),
         (4, ("BEAT", "BELT"), "1 PLAYER", ("belt", 330, 0, 400), "BELT", 118, (120, 230, 120)),
         (6, ("PIN", "BALL"), "1 PLAYER", ("pinball", 270, 10, 460), "FLIPPER", 35, (255, 168, 60))]
PLACES = [(12 + n * 316, 98) for n in range(4)] + [(170 + n * 316, 363) for n in range(3)]


def turned(img, by):
    h, s, v = img.convert("HSV").split()
    return Image.merge("HSV", (h.point(lambda x: (x + by) % 256), s, v)).convert("RGBA")


def game_tile(game, lit):
    _, lines, line, draw, sign, turn, edge = game
    w, h = TW * Z, TH * Z
    img = turned(tile.backdrop(w, h, 78 * Z, 127 * Z, 76 * Z), turn)
    img = tile.with_machine(img, 222 * Z, 76 * Z, 127 * Z, tile.machine(live(*draw) if isinstance(draw, tuple) else screen(draw), sign, edge))
    high = 46 if len(lines) == 2 else 41
    for i, one in enumerate(lines):
        last = i == len(lines) - 1
        tile.title(img, 223 * Z, (124 + (i - (len(lines) - 1) / 2) * high) * Z, one, min(43, 208 / len(one)) * Z, ((255, 244, 150), (255, 150, 30)) if last else (WHITE, mix(edge, WHITE, 0.3)), 305 * Z)
    d = ImageDraw.Draw(img)
    d.rounded_rectangle([158 * Z, 204 * Z, 294 * Z, 236 * Z], 16 * Z, fill=(20, 8, 46))
    text(d, 226 * Z / S, 219.5 * Z / S, line, 20 * Z / S, WHITE, style="Bold")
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
                                            "numButtonsInGroup": COUNT, "handleName": "Data", "gestureBehaviour": "Instant"}, (x, y, TW, TH), PAGE))
    return e
