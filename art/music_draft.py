"""Listening samples for music in the games (own tunes, not in the plugin yet): python music_draft.py OUTDIR
Only voices that the plugin could make itself on the MPC: pulse, saw, triangle, noise and a falling sine for the kick."""
import math
import os
import random
import sys
import wave
from array import array
from functools import lru_cache

SR = 44100
rnd = random.Random(4)
NOTE = {n: i for i, n in enumerate(("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"))}


def hz(name):
    return 440.0 * 2 ** ((NOTE[name[:-1]] + 12 * (int(name[-1]) + 1) - 69) / 12)


@lru_cache(None)
def voice(kind, f, sec, decay=0.5, cut=6000, vibrato=0.0, width=0.5):
    out, n = array("f"), int(sec * SR)
    env, fall, k = 1.0, math.exp(-1 / (decay * SR)), 1 - math.exp(-2 * math.pi * cut / SR)
    phase = a = b = 0.0
    for i in range(n):
        t = i / SR
        bend = vibrato * math.sin(34.6 * t) * min(1, max(0, t * 4 - 0.6)) if vibrato else 0.0
        phase += f * (1 + bend) / SR
        p = phase % 1
        if kind == "pulse":
            x = 0.7 if p < width else -0.7
        elif kind == "saw":
            x = (p * 2 - 1) * 0.6 + ((phase * 1.006) % 1 * 2 - 1) * 0.5
        else:
            x = 2 * abs(2 * p - 1) - 1
        a += (x - a) * k                    # two gentle low-passes
        b += (a - b) * k
        out.append(b * env * min(1, i / 176, (n - i) / 882))
        env *= fall
    return out


@lru_cache(None)
def kick():
    out, phase = array("f"), 0.0
    for i in range(int(0.3 * SR)):
        t = i / SR
        phase += (46 + 190 * math.exp(-t / 0.035)) / SR
        out.append(math.sin(2 * math.pi * phase) * math.exp(-t / 0.1) * min(1, (0.3 - t) / 0.02))
    return out


@lru_cache(None)
def noise(sec, decay, bright):
    out, a = array("f"), 0.0
    for i in range(int(sec * SR)):
        x = rnd.uniform(-1, 1)
        a += (x - a) * 0.4
        out.append((x - a if bright else a * 1.6) * math.exp(-i / SR / decay))
    return out


class Song:
    def __init__(self, bpm, bars):
        self.step = 60 / bpm / 4
        n = int((bars * 16 * self.step + 1.5) * SR)
        self.left, self.right = [0.0] * n, [0.0] * n

    def put(self, x, at, loud, pan=0.0, echo=0.0):
        for n in range(4 if echo else 1):
            i = int((at + n * 3) * self.step * SR)
            p = pan if n % 2 == 0 else -pan or 0.5
            g = loud * echo ** n
            gl, gr, left, right = g * (1 - max(0, p)), g * (1 + min(0, p)), self.left, self.right
            for k, y in enumerate(x[:max(0, len(left) - i)], i):
                left[k] += y * gl
                right[k] += y * gr

    def drums(self, bar, k, s, h, o=""):
        for i in range(16):
            at = bar * 16 + i
            if k[i % len(k)] == "x":
                self.put(kick(), at, 0.75)
            if s[i % len(s)] == "x":
                self.put(noise(0.2, 0.05, False), at, 0.42)
            if h[i % len(h)] == "x":
                self.put(noise(0.05, 0.014, True), at, 0.20, 0.3)
            if o and o[i % len(o)] == "x":
                self.put(noise(0.2, 0.07, True), at, 0.17, 0.3)

    def melody(self, bar, line, kind, loud, **how):
        """"E5:2 -:1 G5:3": note and length in sixteenths"""
        at = bar * 16
        for part in line.split():
            name, n = part.split(":")
            if name != "-":
                self.put(voice(kind, hz(name), float(n) * self.step * 1.05, **how), at, loud, 0.15, 0.32)
            at += float(n)

    def save(self, name):
        top, n, fade = max(max(map(abs, self.left)), max(map(abs, self.right))), len(self.left), int(1.2 * SR)
        out = array("h")
        for i in range(n):
            g = 23000 * min(1, (n - i) / fade)
            out.append(int(math.tanh(self.left[i] / top * 1.5) * g))
            out.append(int(math.tanh(self.right[i] / top * 1.5) * g))
        with wave.open(name, "wb") as f:
            f.setnchannels(2)
            f.setsampwidth(2)
            f.setframerate(SR)
            f.writeframes(out.tobytes())
        print(os.path.basename(name), "%.1f s, peak %.2f" % (n / SR, max(map(abs, out)) / 32768))


def sunny():
    """Coast Run A: open car, sea, major seventh chords"""
    s = Song(116, 12)
    chords = [("F2", "A3 C4 E4 G4"), ("G2", "B3 D4 F4 A4"), ("E2", "G3 B3 D4 F#4"), ("A2", "A3 C4 E4 G4")]
    tune = ["-:2 C5:2 E5:2 G5:2 A5:3 G5:3 E5:2", "D5:6 -:2 D5:2 F5:2 E5:2 D5:2", "B4:4 D5:4 F#5:3 E5:3 D5:2", "E5:10 -:6",
            "-:2 C5:2 E5:2 G5:2 C6:3 B5:3 A5:2", "G5:6 -:2 A5:2 G5:2 F5:2 D5:2", "E5:3 G5:3 B5:4 A5:3 G5:3", "A5:12 -:4"]
    for bar in range(12):
        root, notes = chords[bar % 4]
        s.drums(bar, "x...x...x...x...", "....x.......x..." if bar % 4 < 3 else "....x.......x.xx", "x.xxx.xxx.xxx.xx", "..x...x...x...x.")
        for i, up in ((0, 1), (3, 1), (4, 2), (6, 1), (8, 1), (11, 2), (12, 1), (14, 2)):
            s.put(voice("pulse", hz(root) * up, s.step * 1.8, 0.18, 900, width=0.35), bar * 16 + i, 0.42)
        for i in (2, 6, 7, 10, 14):
            for n, c in enumerate(notes.split()):
                s.put(voice("saw", hz(c), s.step * 1.6, 0.14, 2600), bar * 16 + i, 0.10, (-0.5, 0.5, -0.3, 0.3)[n], 0.2)
        if bar >= 4:
            s.melody(bar, tune[bar - 4], "triangle", 0.34, decay=0.6, vibrato=0.008)
            s.melody(bar, tune[bar - 4], "pulse", 0.07, decay=0.4, cut=3000, width=0.25)
    return s


def night(bars=10):
    """Coast Run B: driving through the night, running arpeggios"""
    s = Song(104, bars)
    chords = [("A1", "A3 C4 E4 A4"), ("F1", "F3 A3 C4 F4"), ("C2", "G3 C4 E4 G4"), ("G1", "G3 B3 D4 G4")]
    tune = ["E5:6 D5:2 C5:4 D5:4", "C5:10 A4:6", "G5:6 E5:2 D5:4 E5:4", "D5:12 -:4", "A5:6 G5:2 E5:4 G5:4", "F5:6 E5:2 C5:8", "E5:4 G5:4 C6:8", "B5:12 -:4"]
    for bar in range(bars):
        root, notes = chords[bar % 4]
        n = [hz(c) for c in notes.split()]
        if bar >= 1:
            s.drums(bar, "x.....x.x.......", "....x.......x...", "x.x.x.x.x.x.x.x.")
        for i in range(16):
            s.put(voice("saw", hz(root) * (2 if i % 4 == 2 else 1), s.step * 0.95, 0.12, 700), bar * 16 + i, 0.44)
            s.put(voice("pulse", n[(0, 1, 2, 3, 2, 1)[i % 6]] * 2, s.step * 1.2, 0.12, 3800, width=0.3), bar * 16 + i, 0.12, 0.6 if i % 2 else -0.6, 0.3)
        if bar >= 2:
            s.melody(bar, tune[(bar - 2) % 8], "saw", 0.20, decay=1.2, cut=2200, vibrato=0.01)
    return s


def machine():
    """Pinball: robot funk; in the game drums and bass would come first and the tune with ramps and multiball"""
    s = Song(124, 12)
    bass = ["E2 - - E2 - - G2 - A2 - - A#2 B2 - D3 -", "E2 - - E2 - - D3 - E3 - - D3 B2 - A2 G2", "A2 - - A2 - - C3 - D3 - - D#3 E3 - G3 -", "B2 - - B2 - A2 - G2 E2 - G2 - A2 - A#2 B2"]
    tune = ["E5:1 -:1 G5:1 E5:2 -:1 A5:1 -:1 A#5:1 A5:1 G5:2 E5:2 D5:2", "E5:1 -:1 G5:1 E5:2 -:1 B5:1 -:1 D6:2 B5:2 A5:4",
            "A5:1 -:1 C6:1 A5:2 -:1 D6:1 -:1 D#6:1 D6:1 C6:2 A5:2 G5:2", "B5:3 A5:3 G5:2 E5:8"]
    for bar in range(12):
        s.drums(bar, "x...x...x...x..." if bar >= 4 else "x.....x...x.....", "....x.......x...", "x.xxx.xxx.xxx.xx" if bar >= 2 else "x...x...x...x...", "..x...x...x...x." if bar >= 4 else "")
        for i, c in enumerate(bass[bar % 4].split()):
            if c != "-":
                s.put(voice("saw", hz(c), s.step * 1.3, 0.13, 1500), bar * 16 + i, 0.46)
                s.put(voice("pulse", hz(c) / 2, s.step * 1.3, 0.16, 500), bar * 16 + i, 0.30)
        if bar >= 4:
            root = ("E", "E", "A", "B")[bar % 4]
            for i in (3, 6, 11, 14):
                for k in (1, 1.189, 1.498, 1.782):
                    s.put(voice("pulse", hz(root + "3") * k, s.step * 0.9, 0.06, 3000, width=0.25), bar * 16 + i, 0.09, 0.4)
        if bar >= 8:
            s.melody(bar, tune[bar % 4], "pulse", 0.17, decay=0.35, cut=4500, width=0.2)
    return s


if __name__ == "__main__":
    os.makedirs(sys.argv[1], exist_ok=True)
    songs = (("Coast Run A sonnig", sunny), ("Coast Run B Nachtfahrt", night), ("Flipper Maschinen-Funk", machine))
    for name, song in songs if len(sys.argv) < 3 else songs[int(sys.argv[2]):int(sys.argv[2]) + 1]:
        song().save(os.path.join(sys.argv[1], "Musik %s.wav" % name))
