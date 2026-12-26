"""Writes the music of the games into Content/ (own tune, made in music_draft.py): python art/music.py

Coast Run.wav = 2 bars of introduction + 8 bars that the plugin repeats. The 8 bars are taken from the second time
round, so that the echoes of the last bar are already in the first one and the repeat is not heard.
"""
import math
import os
import wave
from array import array

from music_draft import SR, night

INTRO, LOOP = 2, 8                      # bars, as in VintageGames.cpp (kIntroPart)

if __name__ == "__main__":
    song = night(INTRO + 2 * LOOP)
    bar = song.step * 16 * SR
    a, b, c = (int(round(n * bar)) for n in (INTRO, INTRO + LOOP, INTRO + 2 * LOOP))
    top = max(max(map(abs, song.left)), max(map(abs, song.right)))
    out = array("h")
    for i in [*range(a), *range(b, c)]:
        for side in (song.left, song.right):
            out.append(int(math.tanh(side[i] / top * 1.5) * 23000))
    folder = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content")
    os.makedirs(folder, exist_ok=True)
    with wave.open(os.path.join(folder, "Coast Run.wav"), "wb") as f:
        f.setnchannels(2)
        f.setsampwidth(2)
        f.setframerate(SR)
        f.writeframes(out.tobytes())
    print("Coast Run.wav %.2f s, intro part %.4f" % (len(out) / 2 / SR, a / (len(out) / 2)))
