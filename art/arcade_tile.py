"""The entry on the Sounds page: tile (270 x 110) and TRACK EDIT icon (64 x 64), see docs/plugin-images.md.

An arcade machine seen from its left side, a disc behind it and slanted stripes. All artwork is our own:
the side shows a sunset as in Coast Run, the screen a round of Break Beat Box.

    python "plugins/Vintage Games/art/arcade_tile.py" [LARGE_PREVIEW.png]
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(PROJECT, "..", "..", "tools"))
import skin_art  # noqa: E402
from breakout_draft import S, mix, text  # noqa: E402

K = 3                                   # the machine is drawn on 420 x 680 units, K pixels each
MW, MH = 420, 680
BLUE, BLACK = (40, 120, 255), (22, 22, 34)
YELLOW, PINK, CYAN, NIGHT = (255, 214, 40), (255, 60, 140), (60, 220, 255), (34, 12, 74)


def solve(rows):
    """Gauss elimination for the eight numbers of a perspective"""
    n = len(rows)
    for i in range(n):
        p = max(range(i, n), key=lambda r: abs(rows[r][i]))
        rows[i], rows[p] = rows[p], rows[i]
        for r in range(n):
            if r != i:
                f = rows[r][i] / rows[i][i]
                rows[r] = [a - f * b for a, b in zip(rows[r], rows[i])]
    return [rows[i][n] / rows[i][i] for i in range(n)]


def paste(img, picture, quad):
    """Lays a flat picture onto four corners: top left, top right, bottom right, bottom left"""
    w, h = picture.size
    rows = []
    for (x, y), (u, v) in zip([(a * K, b * K) for a, b in quad], [(0, 0), (w, 0), (w, h), (0, h)]):
        rows.append([x, y, 1, 0, 0, 0, -u * x, -u * y, u])
        rows.append([0, 0, 0, x, y, 1, -v * x, -v * y, v])
    img.alpha_composite(picture.convert("RGBA").transform(img.size, Image.PERSPECTIVE, solve(rows), Image.BICUBIC))


def side_art():
    w, h = 400, 1240
    img = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(img)
    for y in range(h):
        t = y / 800
        d.line([0, y, w, y], fill=mix((70, 20, 130), (255, 70, 130), t * 2) if t < 0.5 else mix((255, 70, 130), (255, 190, 60), min(1, t * 2 - 1)))
    d.ellipse([60, 330, 340, 610], fill=(255, 236, 120))
    for n in range(6):
        d.rectangle([40, 470 + n * 26, 360, 474 + n * 26 + n * 2], fill=mix((255, 90, 120), (255, 190, 60), n / 5))
    d.rectangle([0, 640, w, h], fill=(20, 90, 170))
    for n in range(5):
        d.rectangle([110 - n * 16, 660 + n * 28, 290 + n * 16, 668 + n * 28], fill=(255, 210, 120))
    d.polygon([(0, 800), (w, 760), (w, h), (0, h)], fill=(24, 16, 52))
    d.line([(0, 800), (w, 760)], fill=YELLOW, width=16)
    d.ellipse([26, 110, 196, 280], fill=PINK)              # a round of Scope Tennis
    d.ellipse([40, 124, 182, 266], fill=(255, 255, 255))
    for x, y0, y1 in ((64, 156, 204), (145, 182, 230)):
        d.rectangle([x, y0, x + 13, y1], fill=NIGHT)
    d.rectangle([103, 186, 119, 202], fill=PINK)
    # colour bars on the plinth
    for n, c in enumerate((PINK, YELLOW, CYAN)):
        d.polygon([(0, 940 + n * 70), (w, 880 + n * 70), (w, 915 + n * 70), (0, 975 + n * 70)], fill=c)
    return img


def screen_art():
    img = Image.new("RGB", (260, 260), (16, 10, 60))
    d = ImageDraw.Draw(img)
    for row, c in enumerate(((255, 70, 80), (255, 160, 40), YELLOW, (80, 220, 100), CYAN)):
        for n in range(6):
            if (row, n) not in ((4, 2), (4, 3), (3, 3)):
                d.rectangle([12 + n * 40, 26 + row * 24, 46 + n * 40, 44 + row * 24], fill=c)
    d.ellipse([126, 160, 146, 180], fill=(255, 255, 255))
    d.rounded_rectangle([90, 220, 170, 236], 8, fill=(255, 255, 255))
    return img


def machine(screen=None, sign="ARCADE", edge=BLUE):
    """screen: 260 x 260, sign: the word on top; the start page of the plugin has one of these for every game"""
    img = Image.new("RGBA", (MW * K, MH * K), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    def shape(points, fill, edge=None, width=5):
        p = [(x * K, y * K) for x, y in points]
        d.polygon(p, fill=fill)
        if edge:
            d.line(p + p[:2], fill=edge, width=width * K, joint="curve")
    # the right wall, seen from inside, then marquee, hood, screen, desk, body
    shape([(322, 22), (330, 72), (298, 118), (322, 285), (402, 356), (300, 330), (268, 120), (300, 40)], (52, 52, 74), edge)
    shape([(142, 78), (324, 68), (292, 116), (107, 135)], (12, 12, 20))
    shape([(107, 135), (292, 116), (320, 288), (143, 335)], (36, 36, 54))
    paste(img, screen or screen_art(), [(132, 148), (270, 138), (292, 278), (156, 306)])
    d = ImageDraw.Draw(img)
    glass = Image.new("RGBA", img.size, (0, 0, 0, 0))
    ImageDraw.Draw(glass).polygon([(x * K, y * K) for x, y in ((132, 148), (190, 144), (160, 220), (143, 222))], fill=(255, 255, 255, 60))
    img.alpha_composite(glass)
    marquee = Image.new("RGB", (190 * S, 56 * S), YELLOW)
    m = ImageDraw.Draw(marquee)
    m.rectangle([0, 0, 190 * S, 5 * S], fill=PINK)
    m.rectangle([0, 51 * S, 190 * S, 56 * S], fill=PINK)
    text(m, 95, 27, sign, 43, NIGHT, style="Black")
    paste(img, marquee, [(135, 10), (323, 22), (323, 68), (142, 78)])
    d = ImageDraw.Draw(img)
    shape([(143, 335), (320, 288), (402, 358), (230, 388)], (70, 74, 110))
    shape([(192, 430), (374, 404), (368, 612), (200, 664)], BLACK, edge)
    shape([(230, 388), (402, 358), (404, 406), (233, 434)], (34, 34, 52), edge)
    # joystick and buttons
    d.line([210 * K, 352 * K, 204 * K, 316 * K], fill=(230, 230, 240), width=7 * K)
    d.ellipse([190 * K, 296 * K, 218 * K, 324 * K], fill=(255, 50, 70))
    for x, y, c in ((262, 348, YELLOW), (291, 342, CYAN), (320, 337, (90, 230, 110)), (272, 328, PINK), (300, 322, (255, 150, 40))):
        d.ellipse([(x - 11) * K, (y - 7) * K, (x + 11) * K, (y + 7) * K], fill=c)
    # coin door with two lit slots
    shape([(250, 462), (322, 450), (320, 560), (252, 578)], (52, 54, 80), (110, 116, 160), 3)
    for x in (264, 292):
        shape([(x, 480), (x + 15, 477), (x + 15, 507), (x, 511)], (255, 50, 60))
    # the left side: laid on and cut to its outline
    side = [(16, 34), (135, 10), (142, 78), (107, 135), (143, 335), (230, 388), (233, 434), (192, 430), (200, 664), (12, 600)]
    flat = Image.new("RGBA", img.size, (0, 0, 0, 0))
    paste(flat, side_art(), [(4, 36), (233, -6), (233, 676), (4, 598)])
    mask = Image.new("L", img.size, 0)
    ImageDraw.Draw(mask).polygon([(x * K, y * K) for x, y in side], fill=255)
    img.paste(flat, (0, 0), mask)
    p = [(x * K, y * K) for x, y in side]
    ImageDraw.Draw(img).line(p + p[:2], fill=edge, width=6 * K, joint="curve")
    return img


def backdrop(w, h, cx, cy, r):
    """Night blue, slanted stripes and the disc; everything in pixels of the big picture"""
    img = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(img)
    for y in range(h):
        d.line([0, y, w, y], fill=mix((58, 18, 120), (22, 10, 60), y / h))
    lean = h * 0.55
    for x, wide, c in ((-0.02, 0.05, PINK), (0.045, 0.022, YELLOW), (0.08, 0.012, CYAN), (0.30, 0.012, CYAN), (0.325, 0.03, PINK),
                       (0.37, 0.018, YELLOW), (0.86, 0.012, CYAN), (0.885, 0.03, PINK), (0.93, 0.05, YELLOW)):
        a, b = x * w, (x + wide) * w
        d.polygon([(a + lean, 0), (b + lean, 0), (b, h), (a, h)], fill=c)
    d.ellipse([cx - r - 14, cy - r - 14, cx + r + 14, cy + r + 14], fill=(22, 10, 60))
    for y in range(int(cy - r), int(cy + r) + 1):
        half = math.sqrt(max(0, r * r - (y - cy) ** 2))
        d.line([cx - half, y, cx + half, y], fill=mix((255, 224, 70), (255, 70, 120), (y - cy + r) / (2 * r)))
    return img.convert("RGBA")


def with_machine(img, height, cx, cy, m=None):
    m = m or machine()
    m = m.resize((round(height * MW / MH), height), Image.LANCZOS)
    x, y = round(cx - m.width / 2), round(cy - height / 2)
    shadow = Image.new("RGBA", img.size, (0, 0, 0, 0))
    shadow.paste((10, 4, 30, 170), (x + 14, y + 10), m.getchannel("A"))
    img.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(9)))
    img.alpha_composite(m, (x, y))
    return img


def title(img, cx, cy, line, size, colours, right):
    """Slanted letters with an outline and a gradient"""
    w, h = img.size
    mask = Image.new("RGB", (w // S * S, h // S * S))
    text(ImageDraw.Draw(mask), cx / S, cy / S, line, size / S, (255, 255, 255), style="Black")
    mask = mask.convert("L").crop((0, 0, w, h))
    mask = mask.transform(mask.size, Image.AFFINE, (1, 0.16, -0.16 * cy, 0, 1, 0), Image.BICUBIC)
    box = mask.getbbox()
    assert box and box[2] <= right, (line, box)
    outline = mask.filter(ImageFilter.MaxFilter(15))
    for n in range(12, 0, -1):
        img.paste((20, 6, 50), (n, n), outline)
    img.paste((20, 6, 50), (0, 0), outline)
    grad = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(grad)
    for y in range(box[1], box[3]):
        d.line([0, y, w, y], fill=mix(*colours, (y - box[1]) / (box[3] - box[1])))
    img.paste(grad, (0, 0), mask)


def tile():
    z = 4
    img = backdrop(270 * z, 110 * z, 47 * z, 55 * z, 45 * z)
    img = with_machine(img, 106 * z, 49 * z, 55 * z)
    title(img, 178 * z, 35 * z, "VINTAGE", 40 * z, ((255, 244, 150), (255, 150, 30)), 264 * z)
    title(img, 178 * z, 74 * z, "GAMES", 40 * z, ((255, 170, 210), PINK), 264 * z)
    small = img.resize((270, 110), Image.LANCZOS)
    mask = Image.new("L", (270 * z, 110 * z), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, 270 * z - 1, 110 * z - 1), 4 * z, fill=255)
    small.putalpha(mask.resize((270, 110), Image.LANCZOS))
    return small, img


def main():
    out = os.path.join(PROJECT, "browser_images")
    os.makedirs(out, exist_ok=True)
    small, large = tile()
    small.save(os.path.join(out, "soundsmode.png"), optimize=True)
    icon = with_machine(backdrop(512, 512, 256, 256, 200), 470, 262, 262)
    skin_art.track_edit_icon(icon, os.path.join(out, "trackedit.png"), focus=(0.5, 0.5), zoom=1.0, glow=True)
    if len(sys.argv) > 1:
        sheet = Image.new("RGB", (1120, 640), (58, 58, 62))
        sheet.paste(large.convert("RGB"), (20, 20))
        sheet.paste(small, (20, 490), small)
        little = Image.open(os.path.join(out, "trackedit.png")).convert("RGBA")
        sheet.paste(little, (320, 512), little)
        big = little.resize((128, 128), Image.LANCZOS)
        sheet.paste(big, (420, 480), big)
        sheet.save(sys.argv[1])


if __name__ == "__main__":
    main()
