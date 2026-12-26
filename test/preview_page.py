"""Puts a page together from skins/TUI.json as the MPC would show it, with every control at rest: python preview_page.py PAGE OUT.png [card] [OUT.rgb]
PAGE: 0 = start page, 1-7 = a game (key in TUI.json: "game ..."). card: with the help card. The .rgb file is the page for livetest.cpp and roadtest.cpp."""
import json
import os
import sys

from PIL import Image

SKIN = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "skins")
KEYS = {0: "game menu", 1: "game pong", 2: "game live 2", 3: "game coast", 4: "game live 4", 5: "game live 5", 6: "game live 6", 7: "game live 7"}


def draw(img, defs, entries, x0, y0, card):
    for e in entries:
        d = e["componentData"]
        x, y, w, h = map(int, map(float, e["bounds"]["bounds"].split()))
        name, kind, data = d["name"], d["type"], d["data"]
        if name == "help" and not card and data.get("onImage", "").startswith("he_card"):
            continue
        pic = None
        if kind == "Image" and data["image"]:
            pic = Image.open(os.path.join(SKIN, data["image"])).convert("RGBA")
            if data["imageType"] == "FilmStrip":
                pic = pic.crop((0, 0, pic.width, pic.height // data["numFrames"]))
        elif kind == "Button":
            pic = Image.open(os.path.join(SKIN, data["offImage"])).convert("RGBA")
        elif kind == "Knob":
            pic = Image.open(os.path.join(SKIN, data["filmStrip"])).convert("RGBA")
            one = pic.height // data["numFrames"]
            pic = pic.crop((0, one * (data["numFrames"] // 2), pic.width, one * (data["numFrames"] // 2 + 1)))
        elif kind in defs:
            draw(img, defs, defs[kind]["componentsData"], x0 + x, y0 + y, card)
        if pic is not None:
            if pic.size != (w, h):
                pic = pic.resize((w, h), Image.LANCZOS)
            img.alpha_composite(pic, (x0 + x, y0 + y))


def main():
    page, out, card = int(sys.argv[1]), sys.argv[2], "card" in sys.argv
    with open(os.path.join(SKIN, "TUI.json"), encoding="utf-8") as f:
        tui = json.load(f)
    defs = {d["key"]: d["value"] for d in tui["pageData"]["componentDefinitions"]["localComponentDefinitions"]}
    img = Image.new("RGBA", (1280, 628), (0, 0, 0, 255))
    draw(img, defs, defs[KEYS[page]]["componentsData"], 0, 0, card)
    img.convert("RGB").save(out)
    for a in sys.argv[3:]:
        if a.endswith(".rgb"):
            with open(a, "wb") as f:
                f.write(img.convert("RGB").tobytes())


if __name__ == "__main__":
    main()
