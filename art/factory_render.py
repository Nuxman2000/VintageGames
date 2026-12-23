"""Calculates all pictures of the factory in BEAT BELT with factory.cpp and puts them into art/factory/ (about 4 minutes).
python factory_render.py [NAME ...]     only the pictures whose name starts like that; belt_skin.py uses them, so run it only after a change of factory.cpp
The path of a Python that has ziglang (or of zig itself) stands in the environment variable ZIG.
"""
import os
import subprocess
import sys
import tempfile

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "factory")
# scene, part of the page x y w h, scale, samples
JOBS = [("hall0", 262, 12, 600, 520, 1, 500), ("panel0", 0, 0, 1280, 628, 1, 350), ("start0", 108, 544, 138, 76, 1, 350), ("sign0", 0, 0, 430, 124, 1, 350)]
JOBS += [("lamps%d" % n, 770, 166, 72, 30, 1, 900) for n in range(5)]
JOBS += [("card%d" % n, 22, 130, 212, 280, 1, 300) for n in range(13)]
JOBS += [("wheel%d" % n, 196, 134, 32, 32, 1, 500) for n in [400] + [c * 100 + s for c in range(4) for s in range(18)]]
JOBS += [("gears%d" % n, 698, 54, 138, 104, 1, 400) for n in range(24)]
for c in range(6):
    JOBS += [("pad%d" % c, 522, 280, 80, 64, 3, 250), ("pile%d" % c, 526, 448, 72, 36, 1, 1200)]
    if c < 5:
        JOBS.append(("next%d" % c, 504, 165, 116, 70, 1, 900))
JOBS.append(("sled0", 444, 484, 236, 48, 1, 1000))

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    tmp = tempfile.mkdtemp()
    exe, raw, zig = os.path.join(tmp, "factory.exe"), os.path.join(tmp, "raw"), os.environ["ZIG"]
    subprocess.check_call(([zig, "-m", "ziglang"] if "python" in os.path.basename(zig).lower() else [zig]) + ["c++", "-std=c++17", "-O3", "-ffast-math", os.path.join(HERE, "factory.cpp"), "-o", exe])
    for name, x, y, w, h, scale, samples in JOBS:
        if len(sys.argv) > 1 and not any(name.startswith(a) for a in sys.argv[1:]):
            continue
        subprocess.check_call([exe, name, raw, *map(str, (x, y, w, h, scale, samples))])
        with open(raw, "rb") as f:
            im = Image.frombytes("RGBA", (w * scale, h * scale), f.read())
        (im if im.getextrema()[3][0] < 255 else im.convert("RGB")).save(os.path.join(OUT, name + ".png"))
    print("ok")
