"""The track of the pinball table: six layers in two styles, own patterns. One source for the plugin (src/beat_table.h),
for the picture (pinball_skin.py) and for the listening samples (beat_draft.py)."""
import os

NOTE = {n: i for i, n in enumerate(("C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"))}
LAYERS = ("KICK", "HAT", "CLAP", "BASS", "CHORDS", "LEAD")
# "x" = a hit on this sixteenth; the kick has two bars, bass, chords and tune have four; "E5:2" = note and length in sixteenths
STYLES = [
    dict(name="Boom Bap", bpm=90, swing=0.28, warm=True, kicks=("x......x..x.....", "x......x..x..x.."), hats="x.x.x.x.x.x.x.x.", claps="....x.......x...", opens="..............x.",
         bass=("D2 - - - - - - D2 - - F2 - - - A2 -", "A#1 - - - - - - A#1 - - D2 - - - F2 -", "G2 - - - - - - G2 - - A#2 - - - D3 -", "A2 - - - - - - A2 - - G2 - E2 - C#2 -"),
         chords=("D3 F3 A3 C4", "D3 F3 A#3 A3", "D3 G3 A#3 F4", "C#3 G3 A3 E4"), stabs=(0, 7, 10),
         tune=("A4:4 C5:2 D5:4 F5:2 E5:2 D5:2", "D5:6 A4:4 F4:6", "G4:2 A#4:2 D5:4 F5:4 D5:4", "E5:6 C#5:4 A4:6")),
    dict(name="Electro", bpm=118, swing=0.0, warm=False, kicks=("x..x..x...x..x..", "x..x..x...x.x..x"), hats="x.xxx.xxx.xxx.xx", claps="....x.......x...", opens="..x.......x.....",
         bass=("E2 - E2 - - E2 - G2 - - E2 - D2 - B1 -", "C2 - C2 - - C2 - E2 - - G2 - C3 - B2 -", "A1 - A1 - - A1 - C2 - - E2 - G2 - A2 -", "B1 - B1 - - B1 - D2 - - F#2 - A2 - B2 -"),
         chords=("G3 B3 D4 E4", "G3 B3 C4 E4", "G3 A3 C4 E4", "F#3 A3 B3 D#4"), stabs=(3, 6, 11, 14),
         tune=("E5:1 -:1 E5:1 G5:2 -:1 A5:2 B5:2 -:2 G5:2 E5:2", "E5:3 D5:3 B4:4 C5:2 D5:2 E5:2", "A5:1 -:1 A5:1 G5:2 -:1 E5:2 D5:2 -:2 E5:2 G5:2", "F#5:3 A5:3 B5:10")),
]


def midi(name):
    return NOTE[name[:-1]] + 12 * (int(name[-1]) + 1)


def tune_steps(line):
    """[(step, note, length)]"""
    out, at = [], 0
    for part in line.split():
        name, n = part.split(":")
        if name != "-":
            out.append((at, midi(name), int(n)))
        at += int(n)
    assert at == 16, line
    return out


def shown(style):
    """The sixteen steps of the first bar for every layer, as the panel shows them"""
    hits = lambda steps: "".join("x" if i in steps else "." for i in range(16))
    return [style["kicks"][0], hits({i for i in range(16) if "x" in (style["hats"][i], style["opens"][i])}), style["claps"],
            hits({i for i, c in enumerate(style["bass"][0].split()) if c != "-"}), hits(set(style["stabs"])), hits({i for i, *_ in tune_steps(style["tune"][0])})]


def write_header(path):
    bits = lambda s: "0x%04x" % sum(1 << i for i, c in enumerate(s) if c == "x")
    row = lambda v: "{ %s }" % ", ".join(map(str, v))
    out = ["// beat_table.h - written by art/pinball_beat.py, change it there.", "", "#ifndef BEAT_TABLE_H", "#define BEAT_TABLE_H", "", "namespace beat {", "",
           "// Drums: one bit for each sixteenth. Notes are MIDI numbers, 0 = nothing; length of the tune in sixteenths.",
           "struct Style { float bpm, swing; bool warm; int kicks[2], hats, opens, claps, stabs; int bass[4][16], chord[4][4], tune[4][16], length[4][16]; };",
           "constexpr int kStyles = %d, kLayers = %d;" % (len(STYLES), len(LAYERS)), "constexpr Style kStyle[kStyles] = {"]
    for s in STYLES:
        tune, length = [[0] * 16 for _ in range(4)], [[0] * 16 for _ in range(4)]
        for bar, line in enumerate(s["tune"]):
            for at, note, n in tune_steps(line):
                tune[bar][at], length[bar][at] = note, n
        bass = [[0 if c == "-" else midi(c) for c in line.split()] for line in s["bass"]]
        assert all(len(b) == 16 for b in bass)
        out += ["    { %.1ff, %.2ff, %s, { %s, %s }, %s, %s, %s, %s,        // %s" % (s["bpm"], s["swing"], str(s["warm"]).lower(), bits(s["kicks"][0]), bits(s["kicks"][1]), bits(s["hats"]),
                                                                              bits(s["opens"]), bits(s["claps"]), bits("".join("x" if i in s["stabs"] else "." for i in range(16))), s["name"])]
        for name, v in (("", bass), ("", [[midi(c) for c in line.split()] for line in s["chords"]]), ("", tune), ("", length)):
            out.append("      { %s }%s" % (",\n        ".join(map(row, v)), "," if v is not length else " },"))
    out += ["};", "", "} // namespace beat", "", "#endif", ""]
    text = "\n".join(out)
    if not os.path.exists(path) or open(path, encoding="utf-8").read() != text:
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)


if __name__ == "__main__":
    write_header(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "beat_table.h"))
