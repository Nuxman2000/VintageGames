// duel_random.h - makes walls for Break Beat Box Duo: the same code and number always give the same wall.
// Fair for both players: the wall is mirrored left and right, turned by half, or both. Two lanes always stay free.
#pragma once
#include <cmath>
#include <cstdint>
namespace duel {
class WallMaker
{
public:
    bool make(uint32_t code, int n, uint8_t* c)           // cells: 0 nothing, 1-8 colours, 9 silver, 11 gold, 12 bomb
    {
        for (int turn = 0; turn < 80; ++turn)
        {
            seed_ = code * 2654435761u + (uint32_t)n * 40503u * 65537u + (uint32_t)turn * 977u + 5; for (int i = 0; i < 4; ++i) rnd();
            way_ = die(3); if (shape(c) && (special(c, n), open(c))) return true;
        }
        return false;
    }
private:
    uint32_t seed_ = 1; int way_ = 0;                     // 0 mirrored left and right, 1 turned by half, 2 both
    float rnd() { seed_ = seed_ * 1664525u + 1013904223u; return (float)(seed_ >> 8) / 16777216.0f; }
    int   die(int n) { return (int)(rnd() * (float)n); }
    void  put(uint8_t* c, int r, int x, uint8_t v) const { c[r * 5 + x] = v; if (way_ != 1) c[r * 5 + 4 - x] = v; if (way_ != 0) c[(9 - r) * 5 + 4 - x] = v; if (way_ == 2) c[(9 - r) * 5 + x] = v; }
    bool shape(uint8_t* c)
    {
        for (int i = 0; i < 50; ++i) c[i] = 0;
        bool lane[10] = {}; const int a = die(5); if (a < 4) lane[a] = lane[a + 1] = lane[9 - a] = lane[8 - a] = true; else lane[0] = lane[9] = lane[4] = lane[5] = true;
        const int kind = die(6), p = die(4), colours = die(5), first = die(8), go = 1 + die(3); const float full = 0.62f + 0.3f * rnd();
        for (int r = 0; r < 10; ++r) for (int x = 0; x < 5; ++x)
        {
            if (lane[r] || c[r * 5 + x]) continue; const int side = x < 2 ? 2 - x : x - 2, up = r < 5 ? 4 - r : r - 5; bool on;
            switch (kind) { case 0: on = true; break; case 1: on = (r + x + p) % 2 == 0; break; case 2: on = side + up < 4 + p % 2; break; case 3: on = (side + p) % 3 != 0; break; case 4: on = side >= up % 3; break; default: on = rnd() < full; }
            if (!on) continue; const int k = colours == 0 ? side * go : colours == 1 ? up * go : colours == 2 ? (side + up) * go : colours == 3 ? ((side + up) & 1) * 3 : (side * side + up) * go; put(c, r, x, (uint8_t)(1 + (first + k) % 8));
        }
        int n = 0; for (int i = 0; i < 50; ++i) n += c[i] != 0; return n >= 14;
    }
    void special(uint8_t* c, int n)
    {
        const int more = n < 8 ? n : 8; const auto some = [&](int count, uint8_t v) { for (int i = 0, k = 0; i < 60 && k < count; ++i) { const int r = die(10), x = die(5); if (c[r * 5 + x] >= 1 && c[r * 5 + x] <= 8) { put(c, r, x, v); ++k; } } };
        some(1 + die(2 + more / 4), 9); some(die(3), 11); some(1 + (die(3) == 0), 12);
    }
    static bool open(const uint8_t* c)                    // every block can be reached from both sides, enough is left to break
    {
        int n = 0; for (int i = 0; i < 50; ++i) n += c[i] && c[i] != 11; if (n < 12) return false;
        for (int side = 0; side < 5; side += 4)
        {
            bool seen[50] = {}; int todo[50], m = 0; for (int r = 0; r < 10; ++r) if (c[r * 5 + side] != 11) { seen[r * 5 + side] = true; todo[m++] = r * 5 + side; }
            while (m) { const int i = todo[--m], r = i / 5, x = i % 5; const int next[4] = { x ? i - 1 : -1, x < 4 ? i + 1 : -1, r ? i - 5 : -1, r < 9 ? i + 5 : -1 }; for (int k : next) if (k >= 0 && !seen[k] && c[k] != 11) { seen[k] = true; todo[m++] = k; } }
            for (int i = 0; i < 50; ++i) if (c[i] && c[i] != 11 && !seen[i]) return false;
        }
        return true;
    }
};
} // namespace duel
