"""The page COAST RUN as the MPC shows it before anything is drawn, for roadtest.cpp: python road_page.py OUT.rgb"""
import glob
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "art"))
from racer_skin import CANVAS  # noqa: E402

skin = os.path.dirname(glob.glob(os.path.join(HERE, "..", "skins", "**", "ra_canvas.png"), recursive=True)[0])
page = Image.open(os.path.join(skin, "ra_page.png")).convert("RGB")
page.paste(Image.open(os.path.join(skin, "ra_canvas.png")).convert("RGB"), CANVAS[:2])
with open(sys.argv[1], "wb") as f:
    f.write(page.tobytes())
print(page.size)
