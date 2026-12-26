// live_panels.cpp - the surroundings of the live games: spaceship (Break Beat Box), space station for two (Duo), factory (Beat Belt), cockpit (Astro Slay).
// live_panels SCENE OUT.rgb samples x y w h SPIN GO CAPS   (as panels.cpp)      SCENE = break, duo, belt, astro
//   GO = 1: the key START instead of PAUSE, CAPS = 1: the keys MUSIC and LEARN PADS (Beat Belt: Q-LINK and PADS, too) are lit
#define PANELS_ONLY_PARTS
#include "panels.cpp"
static const float RX = 1026, RW = 246, BY = 542, BH = 78;
struct Key { float x, w; }; static const Key kMenu{ 10, 72 }, kStart{ 88, 112 }, kHelp{ 890, 122 }, kMusic{ 1026, 118 }, kLearn{ 1154, 118 }, kWide{ 1026, 246 };
static void bolt(float x, float y, float z) { rod(pt(x, y, z), 3.6f / 75, 0.012f, ZZ, STEEL, rgb(150, 156, 164), 0.01f); rod(pt(x, y, z - 0.014f), 1.7f / 75, 0.004f, ZZ, DARK, rgb(20, 22, 26), 0.002f); }
static void hole() { box(13, 1, 1010, 534, -0.02f, 0.03f, PLASTIC, rgb(18, 20, 26), 0.02f, 6); box(17, 5, 1002, 526, -0.055f, 0.01f, DARK, rgb(4, 5, 8), 0.002f, 0); }
static void shipKey(Key k, V c, float g) { box(k.x, BY, k.w, BH, -0.06f, 0.05f, HAZARD, {}, 0.03f, 12); box(k.x + 7, BY + 7, k.w - 14, BH - 14, -0.12f, 0.05f, PLASTIC, rgb(26, 29, 36), 0.02f, 9); box(k.x + 11, BY + 11, k.w - 22, BH - 22, -0.21f, 0.10f, PLASTIC, c, 0.06f, 8).glow = g; }
static void hullKey(Key k, V c, float g) { hull(k.x, BY, k.w, BH); box(k.x + 9, BY + 9, k.w - 18, BH - 18, -0.13f, 0.04f, PLASTIC, rgb(26, 29, 36), 0.02f, 9); box(k.x + 13, BY + 13, k.w - 26, BH - 26, -0.20f, 0.08f, PLASTIC, c, 0.05f, 8).glow = g; }
static void louvre(float x, float y, int n) { for (int i = 0; i < n; ++i) box(x + 13 * (float)i, y, 7, 46, -0.115f, 0.004f, DARK, rgb(12, 14, 18), 0.002f, 3.5f); }
static void sceneBreak(bool two)
{
    light(4, -4.5f, V{ 0.88f, 0.95f, 1.0f } * 2.7f); fill = 0.7f; box(-20, -20, 1320, 668, 0.05f, 0.05f, ENAMEL, kGun, 0.01f, 2); hole();
    const V red = V{ 1.0f, 0.10f, 0.06f }, blue = V{ 0.06f, 0.35f, 1.0f };
    if (two) { strip(24, 537, 510, 537, red); strip(526, 537, 1010, 537, blue); } else strip(24, 537, 1262, 537, kIce);
    for (int i = 0; i < 3; ++i)
    {
        const float y = 8 + 110 * (float)i; hull(RX, y, RW, 104); if (i < 2 || two) { turbine(RX + 52, y + 52, 33); screen(RX + 108, y + 50, 122, 34); continue; }
        rod(pt(RX + 62, y + 52, -0.12f), 43 / 75.0f, 0.05f, ZZ, STEEL, rgb(168, 174, 184), 0.04f); rod(pt(RX + 62, y + 52, -0.17f), 34 / 75.0f, 0.012f, ZZ, DARK, rgb(6, 9, 22), 0.004f);       // porthole
        for (int q = 0; q < 8; ++q) { const V e = deg(22.5f + 45 * (float)q); bolt(RX + 62 + 38.5f * e.x, y + 52 + 38.5f * e.y, -0.175f); } louvre(RX + 126, y + 29, 8);
    }
    hull(RX, 338, RW, 190); screen(RX + 16, 354, RW - 32, 158);
    hull(212, BY, 668, BH); screen(292, BY + 14, 508, BH - 28); for (float x : { 230.0f, 814.0f }) louvre(x, BY + 16, 4);
    shipKey(kMenu, rgb(60, 110, 230), 0.25f); shipKey(kStart, go ? rgb(50, 200, 90) : rgb(255, 150, 30), 0.5f); hullKey(kHelp, rgb(60, 110, 230), 0.25f); hullKey(kWide, caps ? rgb(70, 190, 255) : rgb(70, 76, 90), caps ? 0.5f : 0.0f);
}
static void sceneBelt()
{
    light(5, -4.5f, V{ 1.0f, 0.95f, 0.86f } * 3.3f);
    for (int i = 0; i < 6; ++i) for (int j = 0; j < 3; ++j) { const float x = (float)i * 214, y = (float)j * 210; add(pt(x + 107, y + 105, 0.05f), { 106.4f / 75, 104.4f / 75, 0.05f }, SHEET, rgb(120, 128, 126), 0.012f, 0.02f); }
    hole(); for (float x : { 40.0f, 990.0f }) bolt(x, 537, -0.02f);
    for (int i = 0; i < 3; ++i) { const float y = 8 + 110 * (float)i; plate(RX, y, RW, 104, kCream); dialKnob(RX + 52, y + 54, 33); sunk(RX + 108, y + 50, 122, 34, rgb(158, 192, 156), LCD); }
    plate(RX, 338, RW, 190, kCream); for (int i = 0; i < 2; ++i) { const float y = 386 + 66 * (float)i; box(RX + 22, y, RW - 44, 56, -0.10f, 0.03f, PLASTIC, rgb(34, 34, 36), 0.02f, 10); box(RX + 28, y + 6, RW - 56, 44, -0.17f, 0.09f, PLASTIC, caps ? kYellow : rgb(120, 116, 104), 0.05f, 8).glow = caps ? 0.3f : 0.0f; }
    plate(212, BY, 668, BH, kCream); box(322, BY + 9, 448, BH - 18, -0.13f, 0.03f, WORN, kYellow, 0.015f, 4); for (float y : { BY + 14.0f, BY + BH - 14.0f }) box(326, y - 4, 440, 8, -0.165f, 0.006f, HAZARD, {}, 0.002f, 0);
    for (int s = 0; s < 2; ++s) for (int q = 0; q < 2; ++q) { const float x = s ? 846.0f - 44 * (float)q : 246.0f + 44 * (float)q; gear(pt(x, BY + 39 + (q ? 6.0f : -4.0f), -0.13f), (q ? 19 : 25) / 75.0f, q ? 8 : 10, 0.03f, q ? STEEL : BRASS, q ? kSteel : kBrass, q ? 0.1f : 0.25f); }
    auto key = [&](Key k, V c, float g) { box(k.x, BY, k.w, BH, -0.04f, 0.06f, PLASTIC, rgb(40, 40, 42), 0.02f, 10); box(k.x + 5, BY + 5, k.w - 10, BH - 12, -0.13f, 0.10f, PLASTIC, c, 0.06f, 9).glow = g; };
    key(kMenu, rgb(206, 44, 30), 0); key(kStart, go ? rgb(66, 158, 72) : kYellow, 0); key(kHelp, rgb(52, 104, 168), 0); key(kMusic, caps ? rgb(66, 158, 72) : rgb(120, 116, 104), caps ? 0.2f : 0.0f); key(kLearn, caps ? kYellow : rgb(214, 208, 190), caps ? 0.3f : 0.0f);
}
static void sceneAstro()
{
    light(4, -4.5f, V{ 1.0f, 0.96f, 0.92f } * 2.5f); fill = 0.7f; const V body = rgb(228, 230, 236), dark = rgb(44, 50, 66), orange = rgb(255, 112, 28), navy = rgb(30, 62, 142);
    box(-20, -20, 1320, 668, 0.05f, 0.05f, ENAMEL, body, 0.01f, 2);
    { const V e = deg(-30), f = { -e.y, e.x, 0 }; for (int i = 0; i < 3; ++i) add(pt(1250 + 26 * (float)i, 520 + 30 * (float)i, -0.006f), { 7.5f, i == 1 ? 0.10f : 0.20f, 0.008f }, ENAMEL, i == 0 ? orange : i == 1 ? body : navy, 0.003f, 0, e, f); }      // stripes of the ship
    for (float x : { 206.0f, 885.0f, 1019.0f }) box(x - 1, 536, 2, 100, -0.002f, 0.004f, DARK, rgb(60, 64, 74), 0.001f, 0);
    hole(); strip(24, 537, 1010, 537, V{ 1.0f, 0.36f, 0.05f });
    auto pod = [&](float x, float y, float w, float h) { box(x, y, w, h, -0.03f, 0.05f, STEEL, rgb(130, 136, 148), 0.04f, 18); box(x + 4, y + 4, w - 8, h - 8, -0.07f, 0.045f, PLASTIC, dark, 0.03f, 15); };
    for (int i = 0; i < 2; ++i) { const float y = 8 + 110 * (float)i; pod(RX, y, RW, 104); chromeKnob(RX + 52, y + 52, 36, orange); screen(RX + 108, y + 50, 122, 34); }
    { const float y = 228; pod(RX, y, RW, 104); rod(pt(RX + 60, y + 52, -0.13f), 45 / 75.0f, 0.05f, ZZ, STEEL, rgb(190, 192, 200), 0.03f); rod(pt(RX + 60, y + 52, -0.18f), 39 / 75.0f, 0.012f, ZZ, LCD, rgb(6, 30, 20), 0.004f);       // radar
      for (int q = 0; q < 6; ++q) { const float x = RX + 134 + 42 * (float)(q % 3), v = y + 34 + 38 * (float)(q / 3); box(x - 14, v - 11, 28, 22, -0.13f, 0.03f, STEEL, rgb(120, 124, 134), 0.02f, 5); Shape& s = box(x - 10, v - 7, 20, 14, -0.17f, 0.02f, LIGHT, q == 1 || q == 3 ? rgb(255, 150, 40) : q == 5 ? rgb(255, 60, 40) : rgb(70, 220, 120), 0.01f, 3); s.glow = q == 5 || q == 2 ? 0.12f : 1.0f; } }
    pod(RX, 338, RW, 190); screen(RX + 16, 354, RW - 32, 158);
    pod(212, BY, 668, BH); screen(292, BY + 14, 508, BH - 28); for (float x : { 252.0f, 840.0f }) { rod(pt(x, BY + 39, -0.12f), 26 / 75.0f, 0.04f, ZZ, STEEL, rgb(190, 192, 200), 0.03f); rod(pt(x, BY + 39, -0.16f), 21 / 75.0f, 0.012f, ZZ, PLASTIC, rgb(12, 14, 20), 0.004f); }
    auto key = [&](Key k, V c, float g) { box(k.x, BY, k.w, BH, -0.05f, 0.05f, STEEL, rgb(150, 156, 168), 0.035f, 16); box(k.x + 5, BY + 5, k.w - 10, BH - 10, -0.10f, 0.05f, PLASTIC, rgb(20, 22, 30), 0.02f, 13); box(k.x + 9, BY + 9, k.w - 18, BH - 18, -0.20f, 0.11f, PLASTIC, c, 0.07f, 11).glow = g; };
    key(kMenu, rgb(230, 44, 40), 0.3f); key(kStart, go ? rgb(40, 200, 90) : orange, 0.5f); key(kHelp, navy, 0.4f); key(kMusic, caps ? rgb(255, 150, 40) : rgb(70, 76, 90), caps ? 0.5f : 0.0f); key(kLearn, caps ? rgb(40, 200, 90) : navy, caps ? 0.6f : 0.4f);
}
int main(int argc, char** argv)
{
    if (argc < 11) return 1;
    spin = (float)std::atof(argv[8]); go = argv[9][0] == '1'; caps = argv[10][0] == '1'; const std::string scene = argv[1];
    if (scene == "belt") sceneBelt(); else if (scene == "astro") sceneAstro(); else sceneBreak(scene == "duo");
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
