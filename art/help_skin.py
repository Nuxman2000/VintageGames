"""Help: a "?" on every tile of the start page and a card for every game, "HOW TO PLAY" in three steps.

The card is one large button over the field (the row with START and MENU stays free), its picture darkens the field around it. A tap or a pad
closes it. The plugin opens it when "?" is touched and when a game is opened with its tile for the first time (followPage() in VintageGames.cpp).
"""
import math

from PIL import Image, ImageChops, ImageDraw, ImageFilter

import breakout_extras as extras
from breakout_draft import S
from device_skin import Pen, Z

HELP, ASK = 885, 886                    # as in VintageGames.cpp
CHOICES = {HELP: ["Off", "On"], ASK: ["None", "Scope Tennis", "Break Beat Box", "Coast Run", "Beat Belt", "Break Beat Box Duo", "Pinball", "Astro Slay"]}
W, H = 1280, 532                        # what the button covers
X, Y, WIDE, HIGH = 170, 34, 940, 464    # the card
COL, GAP = 286, 21
WHITE, INK = (255, 255, 255), (30, 28, 30)
RED, BLUE, YELLOW, VIOLET, GREEN = (206, 48, 40), (44, 110, 214), (244, 186, 40), (130, 78, 190), (46, 140, 60)


class Look:
    """Colours: card and its writing, boxes and their writing, what stands out, stripe under the title, button"""
    def __init__(self, paper, ink, box, text, accent, title, stripe, go, go_ink=WHITE, edge=INK):
        self.paper, self.ink, self.box, self.text, self.accent, self.title, self.stripe, self.go, self.go_ink, self.edge = paper, ink, box, text, accent, title, stripe, go, go_ink, edge


TUBE = Look((214, 208, 190), (34, 40, 48), (8, 32, 24), (206, 255, 224), (110, 255, 160), (34, 40, 48), ((34, 40, 48),), (70, 168, 84))
SHIP = Look((158, 163, 170), (26, 32, 44), (12, 18, 30), (226, 240, 250), (120, 225, 255), (26, 32, 44), ((255, 186, 36), (30, 28, 30)), (50, 190, 90))
ARCADE = Look((36, 18, 66), (238, 238, 250), (14, 10, 24), (238, 238, 250), (255, 196, 70), (255, 110, 180), ((255, 60, 150), (255, 130, 70), (255, 214, 90), (40, 210, 220)), (40, 190, 84), edge=(255, 90, 170))
FACTORY = Look((232, 226, 208), (44, 42, 40), (246, 242, 230), (44, 42, 40), (200, 40, 34), (200, 40, 34), ((240, 180, 30), (44, 42, 40)), GREEN)
SPACE = Look((22, 28, 70), (232, 240, 255), (10, 12, 34), (232, 240, 255), (127, 240, 255), (127, 240, 255), ((127, 240, 255), (90, 110, 230), (255, 90, 170)), (50, 190, 90), edge=(127, 240, 255))
LOUNGE = Look((92, 54, 34), (250, 232, 196), (42, 22, 17), (250, 232, 196), (255, 176, 74), (250, 232, 196), ((164, 66, 34), (222, 112, 44), (240, 190, 92), (128, 122, 52)), (150, 160, 70), INK, (206, 160, 84))


class Card(Pen):
    def box(self, x, y, w, h, c, edge=None, r=8, wide=2):
        self.d.rounded_rectangle([x * Z, y * Z, (x + w) * Z, (y + h) * Z], r * Z, fill=c, outline=edge, width=int(wide * Z))

    def oval(self, x, y, r, c, edge=None, wide=2):
        self.d.ellipse([(x - r) * Z, (y - r) * Z, (x + r) * Z, (y + r) * Z], fill=c, outline=edge, width=int(wide * Z))

    def poly(self, points, c):
        self.d.polygon([(x * Z, y * Z) for x, y in points], fill=c)

    def line(self, points, c, wide):
        self.d.line([(x * Z, y * Z) for x, y in points], fill=c, width=round(wide * Z), joint="curve")

    def fit(self, x, y, s, size, c, most, anchor="mm", style="Bold"):
        while self.font(size, style).getlength(s) / Z > most:
            size -= .5
        assert size >= 15, s
        self.text(x, y, s, size, c, anchor, style)

    def arrow(self, x, y, way, c, size=11):
        """way: 0 = right, 90 = down ..."""
        a = math.radians(way)
        self.poly([(x + u * math.cos(a) - v * math.sin(a), y + u * math.sin(a) + v * math.cos(a)) for u, v in ((size, 0), (-size * .8, -size), (-size * .8, size))], c)

    def knob(self, x, y, r, look):
        self.oval(x, y, r, (30, 28, 30), look.text, 2)
        self.oval(x, y, r * .74, (196, 190, 178))
        self.line([(x + r * .2, y - r * .25), (x + r * .5, y - r * .6)], (214, 50, 34), r * .14)

    def pads(self, x, y, colours, words=None, size=32):
        """Two rows of four pads; colours: number -> colour"""
        for n in range(8):
            a, b = x + (n % 4 - 2) * (size + 4) + 2, y + (n // 4 - 1) * (size + 4) + 2
            self.box(a, b, size, size, colours.get(n, (110, 104, 98)), (24, 22, 24), 5, 1.5)
            if words and n in words:
                self.text(a + size / 2, b + size / 2 - 1, words[n], 10.5, WHITE if colours[n] != YELLOW else INK, style="Black")


# --- the pictures in the boxes; x = middle, y = middle
def turn(p, x, y, look):
    p.knob(x, y, 38, look)
    p.arrow(x + 64, y - 18, -90, look.text)
    p.arrow(x + 64, y + 18, 90, look.text)


def sideways(p, x, y, look):
    p.knob(x, y, 38, look)
    p.arrow(x - 66, y, 180, look.text)
    p.arrow(x + 66, y, 0, look.text)


def start(p, x, y, look):
    p.pads(x - 44, y, {5: RED})
    p.box(x + 46, y - 20, 84, 40, look.go, INK, 8)
    p.text(x + 88, y - 1.5, "START", 21, look.go_ink, style="Black")


def goal(p, x, y, look):
    for a, s in ((-52, "11"), (52, "7")):
        p.text(x + a, y - 3, s, 62, look.accent if a < 0 else look.text, style="Black")
    for k in range(5):
        p.line([(x, y - 38 + 17 * k), (x, y - 30 + 17 * k)], look.text, 4)


def blocks(p, x, y, look):
    for r in range(3):
        for n in range(3):
            c = ((RED, YELLOW, GREEN), (BLUE, (190, 196, 204), VIOLET), (YELLOW, GREEN, (222, 170, 50)))[r][n]
            p.box(x - 92 + 31 * n, y - 38 + 27 * r, 28, 24, c, None, 5)
    for k in range(4):
        p.oval(x + 24 + 13 * k, y + 14 - 6 * k, 3.5 if k < 3 else 9, (140, 150, 170) if k < 3 else WHITE)
    p.box(x + 90, y - 36, 14, 60, (230, 232, 238), RED, 7, 4)


def laser(p, x, y, look):
    p.pads(x - 46, y, {5: RED})
    p.box(x + 112, y - 32, 14, 64, (230, 232, 238), RED, 7, 4)
    for b in (-20, 20):
        p.line([(x + 48, y + b), (x + 84, y + b)], YELLOW, 5)


def last(p, x, y, look):
    p.box(x - 118, y - 32, 14, 64, (230, 232, 238), (226, 60, 56), 7, 4)
    p.box(x + 104, y - 32, 14, 64, (230, 232, 238), (50, 120, 236), 7, 4)
    for n in range(3):
        p.box(x - 14, y - 40 + 28 * n, 28, 25, (YELLOW, GREEN, VIOLET)[n], None, 5)
    p.oval(x - 34, y + 4, 9, WHITE)
    p.text(x + 56, y - 4, "+1", 32, (240, 90, 84), style="Black")


def points(p, x, y, look):
    p.text(x - 62, y - 2, "50", 56, look.accent, style="Black")
    p.text(x + 4, y - 2, ":", 44, look.text, style="Black")
    p.text(x + 62, y - 2, "38", 56, look.text, style="Black")


def pedals(p, x, y, look):
    p.pads(x - 40, y, {6: GREEN, 4: RED})
    p.text(x + 86, y - 20, "GAS", 24, (80, 230, 120), style="Black")
    p.text(x + 86, y + 14, "BRAKE", 24, (255, 96, 88), style="Black")


def wheel(p, x, y, look):
    p.oval(x, y, 39, None, (170, 92, 48), 9)
    for a in (0, 180, 90):
        p.line([(x, y), (x + 33 * math.cos(math.radians(a)), y + 33 * math.sin(math.radians(a)))], (150, 150, 160), 7)
    p.oval(x, y, 10, RED)
    p.arrow(x - 66, y, 180, look.text)
    p.arrow(x + 66, y, 0, look.text)


def checkpoint(p, x, y, look):
    p.poly([(x - 24, y - 12), (x + 24, y - 12), (x + 104, y + 42), (x - 104, y + 42)], (92, 92, 108))
    p.poly([(x - 3, y - 6), (x + 3, y - 6), (x + 9, y + 40), (x - 9, y + 40)], WHITE)
    for a in (-78, 78):
        p.line([(x + a, y - 34), (x + a, y + 30)], (190, 190, 204), 5)
    p.box(x - 84, y - 42, 168, 30, look.title, WHITE, 5, 2)
    p.text(x, y - 28.5, "CHECKPOINT", 21, WHITE, style="Black")


def moves(p, x, y, look):
    """A Q-Link or two pads"""
    p.knob(x - 92, y, 30, look)
    p.text(x - 40, y - 2, "OR", 20, look.accent, style="Black")
    p.pads(x + 56, y, {4: RED, 5: BLUE}, {4: "LEFT", 5: "RIGHT"}, 32)


def bombs(p, x, y, look):
    p.pads(x, y, {4: YELLOW, 5: RED}, {4: "SHOT", 5: "BOMB"}, 38)


def pods(p, x, y, look):
    """The three extras of Astro Slay"""
    for a, c, name in ((-84, (255, 150, 60), "SHOTS"), (0, (90, 230, 150), "SHIELD"), (84, (255, 80, 150), "BOMB")):
        p.oval(x + a, y - 12, 25, (28, 40, 96), (190, 220, 255), 2.5)
        if name == "SHOTS":
            for b in (-9, 0, 9):
                p.line([(x + a + b, y - 4 - (8 if b == 0 else 0)), (x + a + b, y - 18 - (8 if b == 0 else 0))], c, 4.5)
        elif name == "SHIELD":
            p.poly([(x + a - 12, y - 25), (x + a + 12, y - 25), (x + a + 12, y - 12), (x + a, y + 4), (x + a - 12, y - 12)], c)
        else:
            p.oval(x + a, y - 12, 12, c, WHITE, 2)
        p.text(x + a, y + 29, name, 17, look.text, style="Black")


def catch(p, x, y, look):
    """A pad falls onto a sled with four stacks"""
    p.box(x - 74, y + 36, 148, 9, YELLOW, INK, 3, 1.4)
    for n, pile in enumerate(((RED,), (BLUE, BLUE), (YELLOW, RED), (GREEN,))):
        for m, c in enumerate(pile):
            p.box(x - 70 + 36 * n, y + 22 - 14 * m, 32, 12, c, INK, 4, 1.4)
    p.box(x - 34, y - 34, 32, 12, BLUE, INK, 4, 1.4)
    p.arrow(x - 18, y - 11, 90, look.accent, 8)


def figures(p, x, y, look):
    def block(a, b, c):
        p.box(x + a, y + b, 20, 20, c, INK, 4, 1.4)
    for n in range(4):
        block(-100, -42 + 21 * n, RED)
        block(-49 + n % 2 * 21, -21 + n // 2 * 21, BLUE)
    for n in range(9):
        block(30 + n % 3 * 21, -32 + n // 3 * 21, (206, 200, 184) if n % 2 else YELLOW)


def three(p, x, y, look):
    p.pads(x, y, {4: RED, 5: YELLOW, 6: RED}, {4: "LEFT", 5: "BALL", 6: "RIGHT"}, 38)


def plunger(p, x, y, look):
    p.line([(x - 74, y + 6), (x - 74, y + 40)], (214, 208, 200), 7)
    for k in range(4):
        p.line([(x - 83, y + 14 + 7 * k), (x - 65, y + 18 + 7 * k)], (150, 140, 130), 2.4)
    p.oval(x - 74, y - 6, 11, (222, 222, 228), INK)
    for k in range(3):
        p.line([(x - 74, y - 24 - 7 * k), (x - 74, y - 27 - 7 * k)], look.accent, 3)
    p.d.arc([(x - 74) * Z, (y - 44) * Z, (x + 6) * Z, (y + 36) * Z], 200, 325, fill=look.accent, width=3 * Z)
    for n, s in enumerate("MPC"):
        p.oval(x + 26 + 38 * n, y + 6, 16, look.accent if n == 1 else (90, 48, 28), look.accent)
        p.text(x + 26 + 38 * n, y + 4.5, s, 20, INK if n == 1 else look.accent, style="Black")


def layers(p, x, y, look):
    for n, (s, k) in enumerate((("KICK", 8), ("HAT", 8), ("CLAP", 6), ("BASS", 3), ("LEAD", 0))):
        b = y - 40 + 18 * n
        p.text(x - 62, b + 7, s, 14.5, look.text if k else (130, 100, 84), "rm", "Bold")
        for i in range(12):
            p.box(x - 54 + 14 * i, b, 11.5, 13, (look.accent if i < 9 else RED) if i < k * 1.5 else (74, 44, 34), None, 2)


def extra_row(p, x, y, look):
    """The seven extras of Break Beat Box with their names"""
    names = ("BIGGER", "FASTER", "STICKY", "3 BALLS", "SLOWER", "LIFE", "LASER")
    for n, (kind, name) in enumerate(zip(extras.ORDER, names)):
        pic = Image.new("RGB", (70 * S, 36 * S), look.paper)
        extras.capsule(pic, 1, 1, kind)
        p.img.paste(pic.resize((70 * Z, 36 * Z), Image.LANCZOS), (int((x + 99 * n) * Z), int((y - 24) * Z)))
        p.d = ImageDraw.Draw(p.img)
        p.text(x + 99 * n + 35, y + 23, name, 15, look.ink, style="Black")


Q = "Bottom Q-Link, touch strip"
STRIP = "TOUCH STRIP: hold its button and choose PITCH BEND, or it will not work here."
WITH_STRIP = (1, 2, 3, 4, 5, 7)            # all but Pinball
# number of the page: name, look, three steps (picture, title, two lines, what stands out), foot: two lines or a drawing
CARDS = {
    7: ("ASTRO SLAY", SPACE, [(sideways, "STEER THE SHIP", Q, "or a finger on the picture", "Fly around pillars and rocks"),
                             (bombs, "TWO PADS", "Hold SHOT to keep firing,", "BOMB clears what is ahead", "Other pads? LEARN PADS"),
                             (pods, "CATCH THE EXTRAS", "More shots, a new shield,", "another bomb", "A hit costs shield and shots")],
        ("Three worlds, each with a boss at the end; after them it starts again, but harder.", "Hits one after the other raise the factor of your points.")),
    1: ("SCOPE TENNIS", TUBE, [(turn, "MOVE THE PADDLE", "Top or bottom Q-Link, strip,", "mod wheel or a finger", "Turn right = up"),
                       (start, "HIT ANY PAD", "Or tap START.", "START again is the pause", "Hit it again for a new game"),
                       (goal, "SCORE", "The ball gets faster", "with every hit", "First to 11 points wins")],
        ("Two players: the top Q-Link is left, the bottom one is right (turn PLAYERS).", "The edge of the paddle gives a steep ball. Too hard? Turn COMPUTER to EASY.")),
    2: ("BREAK BEAT BOX", SHIP, [(turn, "MOVE THE PADDLE", Q, "or a finger on the field", "Turn right = up"),
                           (laser, "HIT ANY PAD", "Serves the ball and lets go", "of a ball that sticks", "Laser: every hit shoots"),
                           (blocks, "BREAK ALL BLOCKS", "Silver needs two hits,", "bombs take others along", "A new wall in every level")], extra_row),
    5: ("BREAK BEAT BOX DUO", SHIP, [(turn, "MOVE THE PADDLE", "Alone: the bottom Q-Link.", "Two: top = left, bottom = right", "Or a finger on your half"),
                               (last, "HIT THE BLOCKS", "A block is a point for", "whoever hit the ball last", "A miss: 5 points for the other"),
                               (points, "WIN", "The first to reach 50 points,", "every wall is a new one", "Any pad starts the game")],
        ("Turn PLAYERS for a game against the computer or against a friend. Extras fly to the player who", "broke the block: larger paddle, three balls, slower ball, laser that shoots by itself, star = 5 points.")),
    3: ("COAST RUN", ARCADE, [(wheel, "STEER", "Bottom Q-Link or a finger", "on the road", "STEER MODE: direct or a wheel"),
                              (pedals, "HOLD A PAD", "The pad that starts is the gas,", "pads with lower notes brake", "Or pitch bend: up and down"),
                              (checkpoint, "BEAT THE CLOCK", "Every checkpoint gives", "extra time and 5000 points", "500 for every car you overtake")],
        ("Fast bends push the car outwards: steer against it or lift the gas.", "Sand and bumps cost speed.")),
    4: ("BEAT BELT", FACTORY, [(moves, "MOVE THE SLED", "The game asks: PADS or Q-LINK?", "You choose the two pads", "Change it at the right"),
                               (catch, "CATCH EVERY PAD", "Four stacks ride on the sled.", "NEXT shows the next colour", "Not more than 5 on a stack"),
                               (figures, "MAKE FIGURES", "Four in a tower or side by side,", "a square or an X in one colour", "The colour then plays music")],
        ("You may miss 3 pads, the 4th ends the game. Every figure gives one miss back.", "A figure that makes the next one is a combo: three times the points and more.")),
    6: ("PINBALL", LOUNGE, [(three, "THREE PADS", "The game asks for them once:", "left, ball, right", "Other pads? LEARN PADS"),
                            (plunger, "SHOOT", "Hold BALL and let go:", "the power decides the lane", "In the lane at the edge: magnet"),
                            (layers, "BUILD THE TRACK", "NEXT says what to hit: these", "shots add instruments", "All six: three balls")],
        ("The left ramp and the tunnel lead to the small room. V I B E lit: double points.", "BALL also bumps the table, but not too often: tilt!")),
}


def card(n):
    name, look, steps, foot = CARDS[n]
    p = Card(Image.new("RGB", (W, H), (6, 6, 8)))
    p.box(X, Y, WIDE, HIGH, look.paper, look.edge, 18, 3)
    p.text(X + 30, Y + 35, name, 43, look.title, "lm", "Black")
    p.text(X + WIDE - 30, Y + 38, "HOW TO PLAY", 25, look.ink, "rm", "Black")
    x0, y0, long = X + 20, Y + 70, WIDE - 40
    if len(look.stripe) == 2:                   # hazard tape
        tape = Image.new("RGB", (long * Z, 12 * Z), look.stripe[0])
        d = ImageDraw.Draw(tape)
        for i in range(-1, long // 24 + 1):
            d.polygon([(i * 24 * Z, 12 * Z), ((i * 24 + 12) * Z, 12 * Z), ((i * 24 + 24) * Z, 0), ((i * 24 + 12) * Z, 0)], fill=look.stripe[1])
        p.img.paste(tape, (x0 * Z, y0 * Z))
    else:
        each = 3 if len(look.stripe) > 1 else 4
        for i, c in enumerate(look.stripe):
            p.box(x0, y0 + each * i, long, each, c, r=0)
    for i, (draw, title, one, two, main) in enumerate(steps):
        x, y = X + 20 + i * (COL + GAP), Y + 98
        c = x + COL / 2
        p.box(x, y, COL, 262, look.box, tuple((a + b) // 2 for a, b in zip(look.box, look.paper)), 12, 2)
        draw(p, c, y + 80, look)
        p.oval(x + 23, y + 23, 15, look.accent)
        p.text(x + 23, y + 21.5, str(i + 1), 21, look.box, style="Black")
        p.fit(c, y + 152, title, 25, look.text, COL - 20, style="Black")
        p.fit(c, y + 184, one, 19.5, look.text, COL - 18, style="SemiBold")
        p.fit(c, y + 209, two, 19.5, look.text, COL - 18, style="SemiBold")
        p.fit(c, y + 237, main, 19.5, look.accent, COL - 18)
    y = Y + (394 if n in WITH_STRIP else 411)
    if callable(foot):
        foot(p, X + 24, y - 3, look)
    else:
        for i, s in enumerate(foot):
            p.fit(X + 26, y - 13 + (26 if n in WITH_STRIP else 28) * i, s, 20, look.ink, WIDE - 236, "lm", "SemiBold")
    if n in WITH_STRIP:
        p.fit(X + 26, Y + 439, STRIP, 20, look.title, WIDE - 236, "lm", "Bold")
    p.box(X + WIDE - 192, Y + 386, 168, 50, look.go, INK, 10, 2)
    p.text(X + WIDE - 108, Y + 409, "GOT IT", 26, look.go_ink, style="Black")
    out = p.done().convert("RGBA")
    m = Image.new("L", (W * 2, H * 2), 0)
    ImageDraw.Draw(m).rounded_rectangle([X * 2, Y * 2, (X + WIDE) * 2, (Y + HIGH) * 2], 36, fill=255)
    m = m.resize((W, H), Image.LANCZOS)
    dark = ImageChops.lighter(m.filter(ImageFilter.GaussianBlur(12)).point(lambda v: 150 + v * 80 // 255), m)
    out.putalpha(dark)
    return out


def paint(save):
    for n in CARDS:
        save(card(n), "he_card%d.png" % n)
    for name, back, ink in (("off", (20, 8, 46), (255, 226, 60)), ("on", (255, 226, 60), (20, 8, 46))):
        img = Image.new("RGBA", (72 * Z, 66 * Z), (255, 255, 255, 0))
        d = ImageDraw.Draw(img)
        d.ellipse([19 * Z, 7 * Z, 65 * Z, 53 * Z], fill=back, outline=WHITE, width=int(2.5 * Z))
        d.text((42 * Z, 28.5 * Z), "?", font=Pen.font(None, 33, "Black"), fill=ink, anchor="mm")
        save(img.resize((72, 66), Image.LANCZOS), "he_ask_%s.png" % name)


def asks(k, places, tile):
    """The "?" on the tiles; places: page -> corner of its tile"""
    return [k.entry("ask", "Button", {"version": 2, "onImage": "he_ask_on.png", "offImage": "he_ask_off.png", "buttonId": n, "numButtonsInGroup": k.menu.COUNT,
                                      "handleName": "Data", "gestureBehaviour": "Instant"}, (x + tile - 73, y + 1, 72, 66), ASK) for n, (x, y) in places.items()]


def layer(k, n):
    """The card over the page of game n"""
    e = k.entry("help", "Button", {"version": 2, "onImage": "he_card%d.png" % n, "offImage": "he_card%d.png" % n, "buttonId": 1, "numButtonsInGroup": 1,
                                   "handleName": "Data", "gestureBehaviour": "Instant"}, (0, 0, W, H), HELP)
    e["bounds"]["version"] = 2
    e["bounds"]["additionalInvalidatingHandles"] = ["IndexedEnabling/1/2/Parameter %d" % HELP]
    return e
