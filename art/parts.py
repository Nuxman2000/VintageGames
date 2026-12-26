"""Tools for all pages, and the round knob with its frame (start page, live games)."""
from PIL import Image, ImageDraw

from breakout_draft import RAINBOW, S, THEMES, mix, sc

T = THEMES["A"]


def small(img, w, h):
    return img.resize((w, h), Image.LANCZOS)


def sprite(w, h, draw):
    """Draws large on black and white and works out the transparency from the difference: soft edges stay clean."""
    a, b = (Image.new("RGB", (w * S, h * S), c) for c in ((0, 0, 0), (255, 255, 255)))
    draw(a)
    draw(b)
    a, b = small(a, w, h), small(b, w, h)
    out = Image.new("RGBA", (w, h))
    pa, pb, po = a.load(), b.load(), out.load()
    for y in range(h):
        for x in range(w):
            alpha = max(0, min(255, 255 - max(pb[x, y][i] - pa[x, y][i] for i in range(3))))
            if alpha:
                po[x, y] = tuple(min(255, pa[x, y][i] * 255 // alpha) for i in range(3)) + (alpha,)
    return out


def film(frames, w, h, save, name):
    assert h * len(frames) <= 8192, name
    img = Image.new("RGBA", (w, h * len(frames)), (0, 0, 0, 0))
    for i, f in enumerate(frames):
        if f is not None:
            img.paste(f, (0, i * h))
    save(img, name)


def paint(save):
    save(sprite(222, 80, lambda i: ImageDraw.Draw(i).rounded_rectangle(sc(0.5, 0.5, 221, 79), 12 * S, fill=T["slot"], outline=T["edge"], width=2 * S)),
         "bo_slot_wide.png")                    # both for the start page and the live games
    knob = []
    for n in range(64):
        def ring(i, n=n):
            d = ImageDraw.Draw(i)
            d.arc(sc(4, 4, 68, 68), 135, 405, fill=T["panel"], width=8 * S)
            if n:
                for k in range(n):       # the ring runs through the rainbow
                    pos = k / 63 * 6.999
                    c = mix(RAINBOW[int(pos)], RAINBOW[int(pos) + 1], pos - int(pos))
                    d.arc(sc(4, 4, 68, 68), 135 + 270 * k / 63, 135 + 270 * (k + 1.3) / 63, fill=c, width=8 * S)
        knob.append(sprite(72, 72, ring))
    film(knob, 72, 72, save, "bo_knob.png")
