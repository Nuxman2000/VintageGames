"""Draws a page with parameter values written by the tests: python preview_game.py VALUES.txt OUT.png [PAGE]
Unlike tools/preview_ui.py it also draws the pucks of the XY pads (as the MPC does: the whole puck stays inside its pad)."""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(PROJECT, "..", "..", "tools"))
import preview_ui as ui  # noqa: E402

plain_draw = ui.Renderer.draw_widget


def draw(self, canvas, ctype, data, label, rect, el, folder, maps, *rest, **more):
    if ctype != "XYPad":
        return plain_draw(self, canvas, ctype, data, label, rect, el, folder, maps, *rest, **more)
    img = self.image(data["image"], folder)
    x, y = (self.model.resolve(data[k + "PositionHandle"]).value for k in "xy")
    canvas.alpha_composite(img, (round(rect[0] + x * (rect[2] - img.width)), round(rect[1] + (1 - y) * (rect[3] - img.height))))


ui.Renderer.draw_widget = draw
folder, params_file = ui.validate.locate(PROJECT)
with open(params_file, encoding="utf-8") as f:
    params = json.load(f)
params = params["params"]
for p in params:                        # scores are whole numbers, but params.json lists the large ones as fractions
    if p.get("name") in ("Best Pinball", "Pin Score", "Best Belt", "Belt Score"):
        p.update(kind="int", min=0, max=9999990 if "Pin" in p["name"] else 9999999)
with open(sys.argv[1]) as f:
    values = {i: float(v) for i, v in enumerate(f.read().split())}
# All games are on one tab: PAGE is the number of the game (1 Scope Tennis, 2 Break Beat Box, 3 Coast Run, 4 Beat Belt, 5 Break Beat Box Duo, 6 Pinball, 7 Astro Slay, 0 menu)
if len(sys.argv) > 3:
    values[403] = int(sys.argv[3]) / 7.0
seen = os.path.join(folder, "Plugin Skins", "TUI.json")
tabs = ui.render_file(seen, params, values, {}, ui.Fonts(), False)[0]
tabs[0][1].convert("RGB").save(sys.argv[2])
