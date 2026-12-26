"""Calculates the pictures of the devices around SCOPE TENNIS and COAST RUN (panels.cpp) and around the live games (live_panels.cpp, names live_...) and puts them into art/devices/ (a few minutes).
python panels_render.py [NAME ...]     only the pictures whose name starts like that; device_skin.py and live_frames.py use them, so run it only after a change of the .cpp files
The path of a Python that has ziglang (or of zig itself) stands in the environment variable ZIG.
"""
import os
import subprocess
import sys
import tempfile

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "devices")
FRAMES, WHEEL = 64, 61
# picture, scene, x y w h, samples, spin, go, caps; a film has all its frames in one picture, one below the other
STILL = [(s, s, 0, 0, 1280, 628, 400, 0 if s == "arcade" else 135, 0, 0) for s in ("scope", "arcade")]
STILL += [("start_" + s, s, 84, 538, 120, 86, 400, 135, 1, 0) for s in ("scope", "arcade")]
# the live games: the page, its keys when they are lit (START instead of PAUSE), the keys Q-LINK and PADS of Beat Belt
STILL += [("live_" + s, "live " + s, 0, 0, 1280, 628, 400, 135, 0, 0) for s in ("break", "duo", "belt", "astro")]
STILL += [("live_%s_on" % s, "live " + s, 0, 542, 1280, 78, 400, 135, 1, 1) for s in ("break", "duo", "belt", "astro")]
STILL += [("live_belt_ask", "live belt", 1048, 386, 202, 122, 400, 135, 1, 1)]
STILL += [("cap", "scope", 1117, 62, 60, 44, 500, 135, 0, 1)]
FILMS = [("knob_scope", "scope", 1034, 134, 72, 72), ("knob_scope2", "scope", 1031, 461, 62, 62), ("knob_arcade", "arcade", 1040, 241, 48, 48),
         ("wheel", "arcade", 1030, 459, 68, 68),
         ("live_knob_break", "live break", 1046, 28, 64, 64), ("live_knob_belt", "live belt", 1042, 26, 72, 72), ("live_knob_astro", "live astro", 1048, 30, 60, 60)]

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    tmp = tempfile.mkdtemp()
    raw, zig = os.path.join(tmp, "raw"), os.environ["ZIG"]
    for src in ("panels", "live_panels"):
        subprocess.check_call(([zig, "-m", "ziglang"] if "python" in os.path.basename(zig).lower() else [zig]) + ["c++", "-std=c++17", "-O3", "-ffast-math", "-w", os.path.join(HERE, src + ".cpp"), "-o", os.path.join(tmp, src + ".exe")])

    def render(scene, x, y, w, h, samples, spin, go, caps):
        exe = os.path.join(tmp, "live_panels.exe" if scene.startswith("live ") else "panels.exe")
        subprocess.check_call([exe, scene.split()[-1], raw, *map(str, (samples, x, y, w, h, spin, go, caps))])
        with open(raw, "rb") as f:
            return Image.frombytes("RGB", (w, h), f.read())
    want = lambda name: len(sys.argv) < 2 or any(name.startswith(a) for a in sys.argv[1:])
    for name, *job in STILL:
        if want(name):
            render(*job).save(os.path.join(OUT, name + ".png"))
            print(name, flush=True)
    for name, scene, x, y, w, h in FILMS:
        if want(name):
            n = WHEEL if name == "wheel" else FRAMES
            film = Image.new("RGB", (w, h * n))
            for i in range(n):
                film.paste(render(scene, x, y, w, h, 220, (i - 30) * 4 if name == "wheel" else 135 + 270 * i / (n - 1), 0, 0), (0, i * h))
            film.save(os.path.join(OUT, name + ".png"))
            print(name, flush=True)
