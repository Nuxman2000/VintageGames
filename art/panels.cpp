// panels.cpp - the devices around SCOPE TENNIS (an oscilloscope of the seventies) and COAST RUN (an arcade machine of the eighties)
// and BREAK BEAT BOX (a spaceship).
// Uses the path tracer in factory.cpp; PC only, called by panels_render.py.
// panels SCENE OUT.rgb samples x y w h SPIN GO CAPS     w x h x 3 bytes, seen straight from the front. SCENE = scope, arcade, ship or duo
//   SPIN = angle of all knobs in degrees (135 = lowest, 405 = highest; wheel: 0 = straight on), GO = 1: the key START instead of PAUSE,
//   CAPS = 1: the sliders have their handles (in the middle)
#define main factoryMain
#include "factory.cpp"
#undef main
static float spin = 135; static bool go = false, caps = false;
static V deg(float a) { const float r = a * 0.0174533f; return { std::cos(r), std::sin(r), 0 }; }
static void light(float x, float y, V c, float w = 6) { flat = true; lamp({ x, y, -7 }, { w, 0, 0 }, { 0, 1.2f, -1.2f }, c); Rect& l = lamps.back(); if (dot(l.n, V{ 8.5f, 4.2f, 0 } - l.at) < 0) l.n = l.n * -1; }
static Shape& box(float x, float y, float w, float h, float z, float half, int mat, V c, float r, float R) { return add(pt(x + w / 2, y + h / 2, z), { w / 150, h / 150, half }, mat, c, r, R / 75); }
static void pointer(float x, float y, float z, float from, float to, float a, V c, float wide = 2.2f) { const V e = deg(a), m = e * ((from + to) / 150); add(pt(x, y, z) + m, { (to - from) / 150, wide / 75, 0.006f }, PLASTIC, c, 0.004f, 0.01f, e, { -e.y, e.x, 0 }); }
// ---------------------------------------------------------------- oscilloscope
static void dialKnob(float x, float y, float r)
{
    const float turn = spin;
    rod(pt(x, y, -0.10f), r / 75, 0.05f, ZZ, PLASTIC, rgb(196, 194, 184), 0.03f); pointer(x, y, -0.152f, r * 0.72f, r * 0.97f, turn, rgb(200, 40, 26));
    const float q = r * 0.66f; rod(pt(x, y, -0.27f), q / 75, 0.15f, ZZ, PLASTIC, rgb(44, 45, 48), 0.035f);
    for (int i = 0; i < 22; ++i) { const V e = deg((float)i * 360 / 22); add(pt(x, y, -0.25f) + e * (q / 75), { 0.022f, 0.022f, 0.13f }, PLASTIC, rgb(44, 45, 48), 0.015f, 0.02f, e, { -e.y, e.x, 0 }); }
    rod(pt(x, y, -0.42f), q * 0.72f / 75, 0.012f, ZZ, STEEL, rgb(205, 206, 206), 0.008f); pointer(x, y, -0.436f, q * 0.18f, q * 0.70f, turn, rgb(30, 30, 32), 1.6f);
}
static void windowed(float x, float y, float w, float h) { box(x - 3, y - 3, w + 6, h + 6, -0.10f, 0.03f, STEEL, rgb(120, 120, 120), 0.02f, 7); box(x, y, w, h, -0.12f, 0.018f, LCD, rgb(16, 26, 22), 0.004f, 5); }
static void slider(float x0, float x1, float y)
{
    box(x0 - 8, y - 6, x1 - x0 + 16, 12, -0.10f, 0.012f, DARK, rgb(18, 18, 20), 0.008f, 6); if (!caps) return; const float x = (x0 + x1) / 2;
    box(x - 13, y - 19, 26, 38, -0.24f, 0.10f, PLASTIC, rgb(48, 49, 52), 0.05f, 5); box(x - 2, y - 17, 4, 34, -0.335f, 0.012f, PLASTIC, rgb(238, 236, 226), 0.005f, 1);
}
static void sceneScope()
{
    light(5, -4.5f, V{ 1.0f, 0.95f, 0.86f } * 3.3f); const V body = rgb(82, 112, 132), face = rgb(222, 217, 200);
    box(-20, -20, 1320, 668, 0.05f, 0.05f, ENAMEL, body, 0.01f, 2);
    plate(1020, 4, 254, 528, face, ENAMEL, -0.03f, 10, false); plate(208, 538, 808, 84, face, ENAMEL, -0.03f, 10, false); plate(1020, 538, 254, 84, face, ENAMEL, -0.03f, 10, false);
    // the hood around the tube
    box(8, 4, 1004, 526, -0.08f, 0.06f, PLASTIC, rgb(52, 56, 60), 0.05f, 26); box(56, 28, 908, 480, -0.13f, 0.02f, DARK, rgb(6, 9, 8), 0.004f, 30);
    for (float y : { 27.0f, 509.0f }) box(44, y - 9, 932, 18, -0.20f, 0.13f, PLASTIC, rgb(40, 43, 46), 0.10f, 9); for (float x : { 53.0f, 967.0f }) box(x - 9, 18, 18, 500, -0.20f, 0.13f, PLASTIC, rgb(40, 43, 46), 0.10f, 9);
    for (float x : { 26.0f, 994.0f }) for (float y : { 22.0f, 512.0f }) { rod(pt(x, y, -0.15f), 8 / 75.0f, 0.03f, ZZ, STEEL, kSteel, 0.02f); add(pt(x, y, -0.181f), { 0.085f, 0.013f, 0.003f }, DARK, rgb(24, 24, 24), 0.001f, 0, deg(x + y), deg(x + y + 90)); }
    for (int i = 0; i < 9; ++i) for (float x : { 27.0f, 993.0f }) box(x - 11, 150 + 28 * (float)i, 22, 8, -0.142f, 0.004f, DARK, rgb(12, 13, 14), 0.002f, 4);       // air slots
    slider(1046, 1248, 86); windowed(1158, 18, 100, 36); slider(1046, 1248, 416); windowed(1158, 348, 100, 36);
    dialKnob(1070, 170, 34); windowed(1120, 168, 138, 40); dialKnob(1070, 280, 34); windowed(1120, 278, 138, 40);
    dialKnob(1062, 492, 29); windowed(1108, 488, 150, 34); dialKnob(1062, 580, 29); windowed(1108, 576, 150, 34);
    for (int i = 0; i < 4; ++i) { const float x = 218 + 200 * (float)i; dialKnob(x + 38, 580, 29); windowed(x + 82, 576, 104, 34); }
    for (int i = 0; i < 2; ++i) { const float x = i ? 88.0f : 10.0f, w = i ? 112.0f : 72.0f; box(x, 540, w, 80, -0.05f, 0.05f, STEEL, rgb(150, 152, 152), 0.03f, 9); box(x + 6, 546, w - 12, 68, -0.18f, 0.11f, PLASTIC, i ? (go ? rgb(70, 168, 84) : rgb(226, 160, 44)) : rgb(214, 208, 190), 0.05f, 8); }
}
// ---------------------------------------------------------------- arcade machine
static void neon(float x0, float y0, float x1, float y1, V c)
{
    const bool wide = x1 - x0 > y1 - y0; const float l = (wide ? x1 - x0 : y1 - y0) / 150; const V m = pt((x0 + x1) / 2, (y0 + y1) / 2, -0.16f);
    rod(m, 0.040f, l, wide ? X : Y, LIGHT, c, 0.039f).glow = 2.6f;
    for (float s : { -1.0f, 1.0f }) { const V o = wide ? V{ 0, s * 0.10f, 0 } : V{ s * 0.10f, 0, 0 }; lamp(m + o + V{ 0, 0, -0.10f }, wide ? V{ l, 0, 0 } : V{ 0, l, 0 }, wide ? V{ 0, 0.05f, 0 } : V{ 0.05f, 0, 0 }, c * 3.4f); if (lamps.back().n.z < 0) lamps.back().n = lamps.back().n * -1; }
}
static void black(float x, float y, float w, float h) { box(x - 4, y - 4, w + 8, h + 8, -0.09f, 0.04f, STEEL, rgb(176, 178, 186), 0.03f, 9); box(x, y, w, h, -0.12f, 0.018f, LCD, rgb(12, 8, 16), 0.004f, 6); }
static void chromeKnob(float x, float y, float r, V c)
{
    const float turn = spin;
    rod(pt(x, y, -0.09f), r / 75, 0.03f, ZZ, STEEL, rgb(190, 192, 200), 0.02f); rod(pt(x, y, -0.22f), r * 0.76f / 75, 0.13f, ZZ, PLASTIC, rgb(26, 24, 32), 0.06f);
    rod(pt(x, y, -0.355f), r * 0.52f / 75, 0.012f, ZZ, STEEL, rgb(214, 216, 224), 0.01f); pointer(x, y, -0.372f, r * 0.05f, r * 0.72f, turn, c, 2.4f);
}
static void button(float x, float y, float w, float h, V c, float g)
{
    box(x, y, w, h, -0.06f, 0.05f, STEEL, rgb(190, 192, 200), 0.035f, 12); box(x + 5, y + 5, w - 10, h - 10, -0.10f, 0.05f, PLASTIC, rgb(18, 16, 22), 0.02f, 9); box(x + 9, y + 9, w - 18, h - 18, -0.20f, 0.11f, PLASTIC, c, 0.07f, 8).glow = g;
}
static void sceneArcade()
{
    light(4, -4.5f, V{ 1.0f, 0.90f, 1.0f } * 2.3f); fill = 0.75f; const V vinyl = rgb(84, 40, 138);
    static const V stripe[5] = { rgb(255, 60, 150), rgb(255, 110, 60), rgb(255, 196, 50), rgb(40, 210, 220), rgb(60, 90, 230) }; const V pink = V{ 1.0f, 0.12f, 0.50f }, cyan = V{ 0.08f, 0.75f, 1.0f };
    box(-20, -20, 1320, 668, 0.05f, 0.05f, ENAMEL, vinyl, 0.01f, 2);
    const V e = deg(-35), f = { -e.y, e.x, 0 };                     // side art: a rainbow runs across the panel
    for (int i = 0; i < 5; ++i) for (float x : { 1120.0f, 560.0f }) add(pt(x + 24 * (float)i, 420 + 34 * (float)i, -0.006f), { 7.0f, 0.18f, 0.008f }, ENAMEL, stripe[i], 0.003f, 0, e, f);
    // screen: black hood, chrome edge
    box(2, 0, 1016, 534, -0.06f, 0.05f, PLASTIC, rgb(16, 14, 20), 0.03f, 14); for (float y : { 60.0f, 526.0f }) box(6, y - 5, 1008, 10, -0.15f, 0.06f, PLASTIC, rgb(22, 20, 28), 0.05f, 5); for (float x : { 12.0f, 1008.0f }) box(x - 5, 56, 10, 474, -0.15f, 0.06f, PLASTIC, rgb(22, 20, 28), 0.05f, 5);
    box(8, 3, 1004, 50, -0.12f, 0.05f, STEEL, rgb(180, 182, 190), 0.03f, 8); { Shape& s = box(13, 8, 994, 40, -0.165f, 0.02f, LIGHT, rgb(255, 235, 215), 0.006f, 5); s.glow = 0.75f; }
    neon(24, 535, 1004, 535, pink); neon(1020, 10, 1020, 524, cyan);
    // speedometer
    rod(pt(1147, 104, -0.08f), 97 / 75.0f, 0.10f, ZZ, STEEL, rgb(206, 208, 216), 0.07f); rod(pt(1147, 104, -0.17f), 86 / 75.0f, 0.03f, ZZ, PLASTIC, rgb(14, 12, 20), 0.02f);
    black(1034, 202, 226, 20);
    for (int i = 0; i < 3; ++i) { const float y = 230 + 76 * (float)i; box(1026, y + 1, 242, 68, -0.03f, 0.03f, PLASTIC, rgb(24, 18, 38), 0.02f, 12); chromeKnob(1064, y + 35, 29, stripe[1]); black(1110, y + 34, 148, 28); }
    { const float y = 458; box(1026, y + 1, 242, 68, -0.03f, 0.03f, PLASTIC, rgb(24, 18, 38), 0.02f, 12); black(1110, y + 34, 148, 28);      // steering wheel
      const V c = pt(1064, y + 35, -0.25f); for (int i = 0; i < 48; ++i) { const V a = deg((float)i * 7.5f); add(c + a * (27 / 75.0f), { 0.055f, 0.034f, 0.055f }, PLASTIC, rgb(176, 104, 58), 0.05f, 0.028f, a, { -a.y, a.x, 0 }); }
      for (float a : { 90.0f, 180.0f, 360.0f }) { const V u = deg(a + spin); add(c + u * 0.17f + V{ 0, 0, 0.02f }, { 0.17f, 0.050f, 0.015f }, STEEL, rgb(206, 208, 216), 0.01f, 0.02f, u, { -u.y, u.x, 0 }); } rod(c + V{ 0, 0, -0.02f }, 0.11f, 0.05f, ZZ, PLASTIC, rgb(224, 30, 46), 0.03f); }
    button(10, 542, 72, 78, rgb(230, 34, 60), 0.35f); button(88, 542, 112, 78, go ? rgb(40, 214, 84) : rgb(255, 186, 36), 0.55f);
    const float win[4][2] = { { 212, 110 }, { 334, 238 }, { 584, 238 }, { 834, 202 } }; for (auto& w : win) { box(w[0], 542, w[1], 78, -0.03f, 0.03f, PLASTIC, rgb(24, 18, 38), 0.02f, 12); black(w[0] + 10, 566, w[1] - 20, 46); }
    box(1048, 542, 222, 78, -0.03f, 0.03f, PLASTIC, rgb(24, 18, 38), 0.02f, 12); chromeKnob(1086, 581, 29, stripe[1]); black(1130, 580, 130, 28);
}
// ---------------------------------------------------------------- spaceship
static const V kHull = rgb(206, 211, 216), kGun = rgb(66, 74, 88), kIce = V{ 0.10f, 0.62f, 1.0f };
static void hull(float x, float y, float w, float h)              // a hull plate with a step at its edge
{
    box(x, y, w, h, -0.03f, 0.04f, STEEL, rgb(104, 112, 124), 0.025f, 14); box(x + 3, y + 3, w - 6, h - 6, -0.07f, 0.04f, ENAMEL, kHull, 0.02f, 12);
    for (float sx : { x + 11, x + w - 11 }) for (float sy : { y + 11, y + h - 11 }) { rod(pt(sx, sy, -0.112f), 3.6f / 75, 0.012f, ZZ, STEEL, rgb(150, 156, 164), 0.01f); rod(pt(sx, sy, -0.126f), 1.7f / 75, 0.004f, ZZ, DARK, rgb(20, 22, 26), 0.002f); }
}
static void screen(float x, float y, float w, float h) { box(x - 5, y - 5, w + 10, h + 10, -0.13f, 0.03f, PLASTIC, rgb(40, 45, 54), 0.025f, 9); box(x, y, w, h, -0.152f, 0.012f, LCD, rgb(5, 14, 26), 0.004f, 6); }
static void strip(float x0, float y0, float x1, float y1, V c)      // a light let into the hull
{
    const bool wide = x1 - x0 > y1 - y0; const float l = (wide ? x1 - x0 : y1 - y0) / 150; const V m = pt((x0 + x1) / 2, (y0 + y1) / 2, -0.06f);
    rod(m, 0.034f, l, wide ? X : Y, LIGHT, c, 0.033f).glow = 2.2f; lamp(m + V{ 0, 0, -0.16f }, wide ? V{ l, 0, 0 } : V{ 0, l, 0 }, wide ? V{ 0, 0.06f, 0 } : V{ 0.06f, 0, 0 }, c * 3.0f); if (lamps.back().n.z < 0) lamps.back().n = lamps.back().n * -1;
}
static void turbine(float x, float y, float r)
{
    const float turn = spin;
    rod(pt(x, y, -0.12f), (r + 9) / 75, 0.03f, ZZ, PLASTIC, rgb(30, 34, 42), 0.02f); rod(pt(x, y, -0.23f), r * 0.80f / 75, 0.12f, ZZ, STEEL, rgb(150, 158, 170), 0.04f);
    for (int i = 0; i < 12; ++i) { const V e = deg((float)i * 30 + turn); add(pt(x, y, -0.24f) + e * (r * 0.80f / 75), { 0.045f, 0.038f, 0.11f }, PLASTIC, rgb(48, 54, 66), 0.02f, 0.025f, e, { -e.y, e.x, 0 }); }
    rod(pt(x, y, -0.355f), r * 0.56f / 75, 0.012f, ZZ, ENAMEL, kHull, 0.01f); pointer(x, y, -0.372f, r * 0.10f, r * 0.72f, turn, rgb(255, 104, 30), 3.0f);
}
static void pipe(float x0, float y0, float x1, float y1)            // exactly 15 wide: the balls bounce off it
{
    const bool wide = x1 - x0 > y1 - y0; const float l = (wide ? x1 - x0 : y1 - y0); rod(pt((x0 + x1) / 2, (y0 + y1) / 2, -0.08f), 0.094f, l / 150, wide ? X : Y, ENAMEL, rgb(150, 162, 178), 0.02f);
    for (float q = 40; q < l - 10; q += 118) { const V m = pt(wide ? x0 + q : (x0 + x1) / 2, wide ? (y0 + y1) / 2 : y0 + q, -0.08f); rod(m, 0.100f, 0.10f, wide ? X : Y, STEEL, rgb(96, 104, 118), 0.02f); rod(m, 0.103f, 0.022f, wide ? X : Y, PLASTIC, rgb(255, 104, 30), 0.01f); }
}
static void keys(int i, float x, float w) { box(x, 542, w, 78, -0.06f, 0.05f, HAZARD, {}, 0.03f, 12); box(x + 7, 549, w - 14, 64, -0.12f, 0.05f, PLASTIC, rgb(26, 29, 36), 0.02f, 9); box(x + 11, 553, w - 22, 56, -0.21f, 0.10f, PLASTIC, i ? (go ? rgb(50, 200, 90) : rgb(255, 150, 30)) : rgb(60, 110, 230), 0.06f, 8).glow = i ? 0.5f : 0.25f; }
static void sceneShip(bool two)
{
    light(4, -4.5f, V{ 0.88f, 0.95f, 1.0f } * 2.7f); fill = 0.7f;
    box(-20, -20, 1320, 668, 0.05f, 0.05f, ENAMEL, kGun, 0.01f, 2);
    for (float x : { 205.0f, 448.0f, 690.0f, 822.0f, 1042.0f }) if (!two) box(x - 1, 536, 2, 100, -0.002f, 0.004f, DARK, rgb(16, 18, 22), 0.001f, 0);
    box(10, 8, 1000, 520, -0.004f, 0.006f, DARK, rgb(6, 8, 16), 0.002f, 0); pipe(10, 8, 1012, 23); pipe(10, 513, 1012, 528); if (!two) pipe(10, 8, 25, 528);
    if (!two) for (float y : { 15.5f, 520.5f }) rod(pt(17.5f, y, -0.10f), 0.125f, 0.10f, ZZ, STEEL, rgb(120, 128, 142), 0.04f);
    strip(1017, 26, 1017, 512, kIce); strip(214, 534, 1262, 534, kIce);
    for (int i = two ? 2 : 0; i < 4; ++i) { const float y = 8 + 110 * (float)i; hull(1026, y, 246, 104); turbine(1078, y + 52, 33); screen(1134, y + 50, 122, 34); }
    hull(1026, 448, 246, 80);
    if (two)
    {
        for (float y : { 8.0f, 118.0f }) { hull(1026, y, 246, 104); screen(1042, y + 36, 214, 34); }
        turbine(1067, 488, 25); screen(1112, 487, 144, 26);
        for (float x : { 212.0f, 846.0f }) { hull(x, 542, 424, 78); screen(x + 238, 553, 168, 56); } hull(648, 542, 186, 78); screen(664, 572, 154, 36);
        for (int i = 0; i < 2; ++i) { const float x = i ? 88.0f : 10.0f, w = i ? 112.0f : 72.0f; keys(i, x, w); } return;
    }
    box(1036, 465, 78, 46, -0.13f, 0.03f, PLASTIC, rgb(40, 45, 54), 0.025f, 18); box(1040, 469, 70, 38, -0.15f, 0.014f, DARK, rgb(8, 10, 16), 0.004f, 17);      // dock and energy tube
    screen(1130, 480, 122, 16); for (float x : { 1128.0f, 1254.0f }) box(x - 5, 471, 10, 34, -0.18f, 0.06f, STEEL, rgb(168, 174, 184), 0.03f, 4); box(1188, 473, 6, 30, -0.18f, 0.05f, STEEL, rgb(168, 174, 184), 0.02f, 2);
    static const float win[3][2] = { { 212, 230 }, { 454, 230 }, { 696, 120 } }; for (auto& w : win) { hull(w[0], 542, w[1], 78); screen(w[0] + 18, 566, w[1] - 36, 42); }
    hull(828, 542, 208, 78); for (int i = 0; i < 5; ++i) { const float x = 842 + 37 * (float)i; box(x, 550, 30, 62, -0.13f, 0.03f, PLASTIC, rgb(40, 45, 54), 0.025f, 9); box(x + 3, 553, 24, 56, -0.15f, 0.014f, DARK, rgb(8, 10, 16), 0.004f, 8); }
    hull(1048, 542, 224, 78); turbine(1089, 581, 25); screen(1134, 580, 122, 26);
    keys(0, 10, 72); keys(1, 88, 112);
}
#ifndef PANELS_ONLY_PARTS                    // live_panels.cpp uses the parts above
int main(int argc, char** argv)
{
    if (argc < 11) return 1;
    spin = (float)std::atof(argv[8]); go = argv[9][0] == '1'; caps = argv[10][0] == '1'; const std::string scene = argv[1];
    if (scene == "scope") sceneScope(); else if (scene == "arcade") sceneArcade(); else sceneShip(scene == "duo");
    const int samples = std::atoi(argv[3]), W = std::atoi(argv[6]), H = std::atoi(argv[7]); const float left = (float)std::atof(argv[4]), top = (float)std::atof(argv[5]);
    for (int i = 0; i < (int)shapes.size(); ++i) order.push_back(i);
    build(0, (int)shapes.size()); std::vector<uint8_t> out((size_t)(W * H * 3)); std::atomic<int> row{ 0 };
    auto work = [&] { for (int y; (y = row++) < H;) for (int x = 0; x < W; ++x)
    {
        Rnd r{ (uint32_t)((y + (int)top) * 7919 + (x + (int)left) * 104729 + 12345) | 1u }; for (int i = 0; i < 6; ++i) r();
        V sum; for (int s = 0; s < samples; ++s) { float a; V c = shine(pt(left + (float)x + r(), top + (float)y + r(), -6), { 0, 0, 1 }, r, a); const float m = std::max(c.x, std::max(c.y, c.z)); if (m > 4) c = c * (4 / m); sum = sum + c; }
        const V c = sum * (1.0f / (float)samples); auto tone = [](float v) { v *= 0.80f; v = (v * (2.51f * v + 0.03f)) / (v * (2.43f * v + 0.59f) + 0.14f); return (uint8_t)std::lround(255 * std::pow(clamp01(v), 1 / 2.2f)); };
        uint8_t* p = &out[(size_t)((y * W + x) * 3)]; p[0] = tone(c.x); p[1] = tone(c.y); p[2] = tone(c.z);
    } };
    std::vector<std::thread> t; for (unsigned i = 0, n = std::max(2u, std::thread::hardware_concurrency() / 2); i < n; ++i) t.emplace_back(work); for (auto& q : t) q.join();
    std::FILE* f = std::fopen(argv[2], "wb"); if (!f) return 1; std::fwrite(out.data(), 1, out.size(), f); std::fclose(f); return 0;
}
#endif
