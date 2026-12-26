"""The table BEAT MACHINE (since 3.0.0): one plan for the picture (pinball_art.py, pinball_skin.py) and for the ball (src/pinball_table.h is
written from here).

748 x 522 pixels, y downwards, FLAT: the ball rolls on this plan, tilt() says where a place is in the leaned picture. Three rooms in one plane:
  main field   x 236-704, two flippers, slings, two ramps, tunnel at the left, lock in the front of the deck, plunger lane at the right
  deck         raised, with the bumpers KICK CLAP HAT and two small flippers; its rim is a wall for the balls below, the ramps carry a ball
               over it, the lanes M P C let one in from the top, and the way out is between the flippers
  small room   x 18-200 below the turntable: the tunnel ends there; one flipper, targets B E A T, bumpers TOM and CONGA, buttons V I B E;
               what falls down there is shot up again through a glass tube along the record
After a change: python art/make_skin.py, then build again.
"""
import math
import os

W, H, R = 748, 522, 10                  # table, radius of the ball
MID = 470                               # the middle between the flippers
TILT = 0.84                             # width of the far edge of the leaned table


def tilt(x, y):
    """Place on the plan -> place in the picture, and the size there. The same formula is in VintageGames.cpp."""
    v = 1 - y / H
    s = 1 / (1 + v * (1 / TILT - 1))
    return W / 2 + (x - W / 2) * s, H * (1 - v * s / TILT), s


def mirror(points):
    return [(2 * MID - x, y) for x, y in points]


def arc(cx, cy, r, a, b, n=16):
    return [(cx + r * math.cos(math.radians(a + (b - a) * k / n)), cy + r * math.sin(math.radians(a + (b - a) * k / n))) for k in range(n + 1)]


def curve(keys, n=14):
    """A smooth way through the points"""
    out, k = [], [keys[0]] + list(keys) + [keys[-1]]
    for a, b, c, d in zip(k, k[1:], k[2:], k[3:]):
        for i in range(n):
            t = i / n
            out.append(tuple(0.5 * (2 * b[j] + (c[j] - a[j]) * t + (2 * a[j] - 5 * b[j] + 4 * c[j] - d[j]) * t * t + (3 * b[j] - a[j] - 3 * c[j] + d[j]) * t ** 3) for j in (0, 1)))
    return out + [keys[-1]]


def sides(pts, wide):
    left, right = [], []
    for i, (x, y) in enumerate(pts):
        (ax, ay), (bx, by) = pts[max(0, i - 1)], pts[min(len(pts) - 1, i + 1)]
        n = max(1e-3, math.hypot(bx - ax, by - ay))
        nx, ny = -(by - ay) / n * wide, (bx - ax) / n * wide
        left.append((x + nx, y + ny))
        right.append((x - nx, y - ny))
    return left, right


# --- main field
TUBE = [(216, 500), (216, 400), (216, 282), (248, 228), (290, 164), (316, 96), (330, 36)]
TUBE_WAY = curve(TUBE)
TUBE_SIDES = sides(TUBE_WAY, 13)
RECORD = (112, 82, 177)                                                 # middle and rim of the turntable
OUTER = [(322, 36), (322, 6), (640, 6)] + arc(640, 104, 98, -90, 0) + [(738, 512)]
LANE_WALL = [(704, 150), (704, 512)]
LEFT_WALL = [(236, 290), (236, 512)]
TUBE_WALL = [p for p in max(TUBE_SIDES, key=lambda q: q[len(q) // 2][0]) if 50 <= p[1] <= 292][::3]
FLAP = [(322, 36), (392, 60)]                                           # a flap over the end of the tube: out, but not in
ROOF = [(236, 359), (298, 339)]                                         # a ledge: what lands here rolls into the tunnel
RIM_L = [(392, 60), (374, 64), (346, 92), (346, 220), (400, 253)]       # the deck from outside
RIM_R = [(548, 62), (580, 62), (610, 90), (610, 211), (540, 253)]
SHELF_L, SHELF_R = [(346, 168), (404, 199)], [(610, 156), (536, 199)]   # lead to the flippers of the deck
OUT_L = [(404, 206), (428, 238), (428, 253)]                            # the way out of the deck
OUT_R = mirror(OUT_L)
LANE_POSTS = [[(x, y), (x, 80)] for x, y in ((392, 62), (444, 55), (496, 55), (548, 55))]
GUIDE = [(278, 384), (278, 420), (372, 456)]
SLING = [(308, 362), (308, 402), (350, 418)]                            # the long side kicks
GATE = [(704, 150), (732, 124)]                                         # lets the ball out of the plunger lane, but not back in
BACK = [(704, 332), (674, 357)]                                         # a flap: sends balls that fall down at the right back to the flipper, lets shots pass from below
TRAP = [(400, 253), (540, 253)]                                         # the front of the deck, open from above
LANE_X, LANE_Y = (418, 470, 522), 72
BUMPERS = [(392, 128, 25), (470, 140, 25), (548, 128, 25), (41, 326, 16), (101, 324, 17)]       # KICK, CLAP, HAT, TOM, CONGA
LOCK = (MID, 270)
TUNNEL = (258, 332)
PLUNGER = (721, 470)
# --- small room
ROOM = 218                              # everything left of this x belongs to it
CEILING = [(x, RECORD[1] + math.sqrt(RECORD[2] ** 2 - (x - RECORD[0]) ** 2)) for x in range(18, 201, 14)] + [(200, 235.6)]
ROOM_L, ROOM_R = [(18, 232), (18, 512)], [(200, 236), (200, 462)]
ROOM_FLOOR = [(18, 484), (200, 508), (232, 510)]
SLOPE, SLOPE_ROOF = [(18, 402), (52, 420)], [(18, 352), (42, 358), (64, 374)]
TUNNEL_OUT = (44, 388)
TARGETS = [(42, 262), (74, 273), (106, 274), (138, 267)]                # B E A T, 26 wide
VIBE = [(188, 272 + 34 * k) for k in range(4)]                          # V I B E, 28 high, at the right wall
# points, half the thickness, bounce
WALLS = [(OUTER, 4, 0.3), (LANE_WALL, 4, 0.3), (LEFT_WALL, 4, 0.3), (TUBE_WALL, 2.5, 0.35), (FLAP, 2.5, 0.25), (ROOF, 3, 0.35), (RIM_L, 3, 0.4), (RIM_R, 3, 0.4),
         (SHELF_L, 2.5, 0.3), (SHELF_R, 2.5, 0.3), (OUT_L, 2.5, 0.2), (OUT_R, 2.5, 0.2), (GUIDE, 3, 0.25), (mirror(GUIDE), 3, 0.25),
         (CEILING, 2, 0.4), (ROOM_L, 4, 0.35), (ROOM_R, 3, 0.35), (ROOM_FLOOR, 3, 0.2), (SLOPE, 3, 0.1), (SLOPE_ROOF, 3, 0.35)] + [(q, 2.5, 0.4) for q in LANE_POSTS]
POSTS, POST_R = [(278, 382), (2 * MID - 278, 382)], 4
# flippers: pivot, length, down, up (degrees), thick, side (0 = left pad), speed. 0/1 below, 2/3 on the deck, 4 in the small room
FLIPS = [((376, 462), 77, 28, -36, 12, 0, 14), ((564, 462), 77, 28, -36, 12, 1, 14), ((414, 206), 38, 22, -28, 8, 0, 18), ((526, 206), 38, 22, -28, 8, 1, 18),
         ((58, 428), 74, 30, -26, 11, 0, 11)]
# --- ways that the ball follows without hitting anything
RAMP_L = [(350, 340), (350, 296), (354, 240), (366, 196), (376, 164)]
RAMP_R = [(624, 338), (650, 296), (674, 240), (670, 172), (640, 126), (592, 118)]
MAGNET = [(257, 456), (256, 410), (262, 372), (276, 350), (290, 360), (293, 392)]                # from the outlane back to the inlane
RAMPS = [curve(k, 8) for k in (RAMP_L, RAMP_R, MAGNET, mirror(MAGNET))] + [TUBE_WAY[::2] + [(338, 28), (350, 28)]]


def write_header(path):
    f = lambda v: "%.2ff" % v
    seg = [(a, b, half, bounce) for points, half, bounce in WALLS for a, b in zip(points, points[1:])]
    seg += [(a, b, 3, 0.4) for tri in (SLING, mirror(SLING)) for a, b in ((tri[0], tri[1]), (tri[1], tri[2]))]
    points = [p for ramp in RAMPS for p in ramp]
    starts = [sum(len(r) for r in RAMPS[:i]) for i in range(len(RAMPS) + 1)]
    pairs = lambda name, v: "constexpr float %s[%d][2] = { %s };" % (name, len(v), ", ".join("{ %s, %s }" % (f(x), f(y)) for x, y in v))
    single = lambda name, v, half, bounce: "constexpr Segment %s = { %s };" % (name, ", ".join(f(x) for x in (*v[0], *v[1], half, bounce)))
    flips = ["{ %s, %d, %s }" % (", ".join("%.4ff" % v for v in (p[0], p[1], n, math.radians(d), math.radians(u), thick)), side, f(speed)) for p, n, d, u, thick, side, speed in FLIPS]
    place = lambda name, p: "constexpr float k%sX = %s, k%sY = %s;" % (name, f(p[0]), name, f(p[1]))
    text = "\n".join([
        "// pinball_table.h - written by art/pinball_table.py, change it there.", "",
        "#ifndef PINBALL_TABLE_H", "#define PINBALL_TABLE_H", "", "namespace pinball {", "",
        "struct Segment { float x0, y0, x1, y1, half, bounce; };",
        "struct Flip { float x, y, length, down, up, thick; int side; float speed; };        // angles in radians, as for a left flipper; radians/s",
        "constexpr float kFieldW = %s, kFieldH = %s, kR = %s, kMid = %s, kTiltFar = %s;" % (f(W), f(H), f(R), f(MID), f(TILT)),
        "constexpr float kRoom = %s;                 // the small room is left of this x" % f(ROOM),
        "constexpr int kNumWalls = %d;" % len(seg),
        "constexpr Segment kWalls[kNumWalls] = {",
        *("    { %s }," % ", ".join(f(v) for v in (*a, *b, half, bounce)) for a, b, half, bounce in seg), "};",
        single("kGate", GATE, 2, 0.3), single("kTrap", TRAP, 3, 0.4), single("kBack", BACK, 3, 0.3),
        "constexpr Segment kSlings[2] = { %s };" % ", ".join("{ %s }" % ", ".join(f(v) for v in (*t[0], *t[2], 3, 0.4)) for t in (SLING, mirror(SLING))),
        "constexpr int kNumFlips = %d;" % len(FLIPS),
        "constexpr Flip kFlips[kNumFlips] = { %s };        // main left, main right, deck left, deck right, small room" % ", ".join(flips),
        "constexpr int kBumpers = %d;" % len(BUMPERS),
        "constexpr float kBumperAt[kBumpers][3] = { %s };        // KICK, CLAP, HAT, TOM, CONGA: x, y, radius" % ", ".join("{ %s }" % ", ".join(map(f, b)) for b in BUMPERS),
        pairs("kTargetAt", TARGETS), pairs("kVibeAt", VIBE), pairs("kPostAt", POSTS),
        "constexpr float kLaneX[3] = { %s }, kLaneY = %s;" % (", ".join(map(f, LANE_X)), f(LANE_Y)),
        "constexpr float kPostR = %s, kTargetHalf = 10.0f, kVibeHalf = 11.0f, kVibeThick = 9.0f;" % f(POST_R),
        "constexpr float kRecordX = %s, kRecordY = %s, kRecordR = %s;        // the turntable is the ceiling of the small room" % tuple(map(f, RECORD)),
        place("Lock", LOCK), place("Tunnel", TUNNEL), place("TunnelOut", TUNNEL_OUT), place("Plunger", PLUNGER),
        "constexpr int kRamps = %d, kRampStart[%d] = { %s };             // two ramps, two ways of the magnets, the tube" % (len(RAMPS), len(starts), ", ".join(map(str, starts))),
        pairs("kRampAt", points), "", "} // namespace pinball", "", "#endif", ""])
    old = open(path, encoding="utf-8").read() if os.path.exists(path) else ""
    if old != text:
        with open(path, "w", encoding="utf-8", newline="\n") as out:
            out.write(text)


if __name__ == "__main__":
    write_header(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "pinball_table.h"))
