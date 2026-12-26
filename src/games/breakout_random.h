// breakout_random.h - makes levels for Break Beat Box: the same code and number always give the same level.
// The upper and lower half mirror each other. Every block that can break can be reached, gold never closes anything off.
#pragma once
#include <cmath>
#include <cstdint>

namespace breakout {

constexpr int kGenCols = 8, kGenRows = 10, kGenCells = 80;
// cells: 0 nothing, 1-8 colours, 9 silver, 11 gold, 12 bomb (takes its neighbours along)

class LevelMaker
{
public:
    // n: number of the level, higher = more silver, gold and bombs. False: nothing good found (never seen in the test)
    bool make(uint32_t code, int n, uint8_t* cell)
    {
        for (int turn = 0; turn < 60; ++turn)
        {
            seed_ = code * 2654435761u + (uint32_t)n * 40503u * 65537u + (uint32_t)turn * 977u + 1; for (int i = 0; i < 4; ++i) rnd();
            if (shape(cell) && (colours(cell), special(cell, n), open(cell))) return true;
        }
        return false;
    }

private:
    uint32_t seed_ = 1;
    float rnd() { seed_ = seed_ * 1664525u + 1013904223u; return (float)(seed_ >> 8) / 16777216.0f; }
    int   die(int n) { return (int)(rnd() * (float)n); }
    static void both(uint8_t* c, int r, int x, uint8_t v) { c[r * 8 + x] = v; c[(9 - r) * 8 + x] = v; }

    // r = 0 (edge) .. 4 (middle), x = 0 (far) .. 7 (near the paddle)
    struct Form { int kind, a, b; float p, q; };
    Form form() { Form f; f.kind = die(9); f.a = die(4); f.b = die(3); f.p = rnd(); f.q = rnd(); return f; }
    static bool in(const Form& f, int r, int x)
    {
        const float up = 4.5f - (float)r, cx = (float)x - 3.5f;
        switch (f.kind)
        {
        case 0:  return x >= f.b && x < 8 - f.a / 2;                                                       // wall
        case 1:  return (x + f.a) % (2 + f.b / 2) != 0;                                                    // columns
        case 2:  return (r + f.a) % (2 + f.b / 2) != 0;                                                    // rows
        case 3:  return std::fabs(cx) * 1.15f + up < 3.4f + f.p * 1.8f;                                    // diamond
        case 4:  { const float d = std::sqrt(cx * cx * 1.3f + up * up); return std::fmod(d + f.p, 2.0f) > 0.75f; }      // rings
        case 5:  return f.a & 1 ? (float)x > up * (0.7f + f.p) - 0.5f : 7.0f - (float)x > up * (0.7f + f.p) - 0.5f;      // arrow
        case 6:  return (r / (1 + f.b / 2) + x / (1 + f.a / 2)) % 2 == 0;                                  // chequers
        case 7:  return std::fabs(cx - 2.2f * std::sin(up * (0.7f + f.p) + f.q * 6)) < 1.4f + f.q;         // wave
        default: return (r + x + f.a) % 4 != 0;                                                            // slanted lines
        }
    }
    bool shape(uint8_t* c)
    {
        const int way = die(4); const Form f = form(), g = form(); bool half[5][8];
        if (way == 3)                                     // a creature: chance, smoothed
        {
            for (auto& r : half) for (bool& b : r) b = rnd() < 0.56f;
            for (int turn = 0; turn < 2; ++turn) { bool was[5][8]; for (int r = 0; r < 5; ++r) for (int x = 0; x < 8; ++x) was[r][x] = half[r][x];
                for (int r = 0; r < 5; ++r) for (int x = 0; x < 8; ++x) { int k = 0; for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) { const int rr = r + j > 4 ? 4 : r + j, xx = x + i; if ((i || j) && rr >= 0 && xx >= 0 && xx < 8) k += was[rr][xx]; } half[r][x] = was[r][x] ? k >= 3 : k >= 5; } }
        }
        else for (int r = 0; r < 5; ++r) for (int x = 0; x < 8; ++x) { const bool a = in(f, r, x), b = in(g, r, x); half[r][x] = way == 0 ? a : way == 1 ? a && b : a != b; }
        int n = 0; for (int r = 0; r < 5; ++r) for (int x = 0; x < 8; ++x) { both(c, r, x, half[r][x]); n += 2 * half[r][x]; }
        return n >= 30 && n <= 70;
    }
    void colours(uint8_t* c)
    {
        const int way = die(6), a = die(8), b = 2 + die(5), go = die(2) ? 1 : 7;
        for (int r = 0; r < 5; ++r) for (int x = 0; x < 8; ++x) if (c[r * 8 + x])
        {
            const float up = 4.5f - (float)r, cx = (float)x - 3.5f; int k;
            switch (way)
            {
            case 0:  k = x * go + a; break;
            case 1:  k = r * go + a; break;
            case 2:  k = (int)(std::sqrt(cx * cx + up * up) * 1.3f) * go + a; break;
            case 3:  k = (r + x) * go + a; break;
            case 4:  k = (r + x) & 1 ? a : a + b; break;
            default: k = x & 1 ? a : a + b; break;
            }
            both(c, r, x, (uint8_t)(1 + (k & 7)));
        }
    }
    void special(uint8_t* c, int n)
    {
        const int more = n < 12 ? n : 12, line = die(3); const float silver = 0.015f * (float)more;
        if (n > 1) for (int r = 0; r < 5; ++r) for (int x = 0; x < 8; ++x) if (c[r * 8 + x] && (line == 0 ? x == 7 - (int)(silver * 8) && n > 3 : rnd() < silver)) both(c, r, x, 9);
        const int gold = n < 3 ? 0 : die(2 + more / 4), bombs = 1 + die(2 + more / 5);
        for (int i = 0; i < gold; ++i) both(c, die(5), 1 + die(6), 11);
        for (int i = 0, k = 0; i < 40 && k < bombs; ++i) { const int r = die(5), x = die(8); if (c[r * 8 + x] >= 1 && c[r * 8 + x] <= 8) { both(c, r, x, 12); ++k; } }
    }
    // from the open side through everything but gold
    static bool open(const uint8_t* c)
    {
        bool seen[80] = {}; int todo[80], n = 0;
        for (int r = 0; r < 10; ++r) if (c[r * 8 + 7] != 11) { seen[r * 8 + 7] = true; todo[n++] = r * 8 + 7; }
        while (n) { const int i = todo[--n], r = i / 8, x = i % 8; const int next[4] = { x ? i - 1 : -1, x < 7 ? i + 1 : -1, r ? i - 8 : -1, r < 9 ? i + 8 : -1 }; for (int k : next) if (k >= 0 && !seen[k] && c[k] != 11) { seen[k] = true; todo[n++] = k; } }
        for (int i = 0; i < 80; ++i) if (c[i] && c[i] != 11 && !seen[i]) return false;
        return true;
    }
};

} // namespace breakout
