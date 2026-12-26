// space_music.h - the music of ASTRO SLAY: three own tunes in A minor, 138 BPM, each with a version for the boss.
// Everything is calculated: no recordings. A tune is a loop; tails and echoes run over the end into the beginning.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace space {

constexpr double kBpm = 138.0;
constexpr int    kRate = 44100;

class Music
{
public:
    std::vector<float> L, R;
    int bad = 0;                                          // melodies whose bars are not full (for the test)

    // tune 0-2; boss: the 8 bars for the boss, else 16 bars
    void make(int tune, bool boss)
    {
        bars_ = boss ? 8 : 16; step_ = 60.0 / kBpm / 4 * kRate; n_ = (int)(bars_ * 16 * step_ + 0.5);
        for (Bus* b : { &drum_, &bass_, &chord_, &lead_ }) { b->l.assign((size_t)n_, 0); b->r.assign((size_t)n_, 0); }
        duck_.assign((size_t)n_, 1.0f); seed_ = 77;
        if (boss) bossTune(tune); else if (tune == 0) overdrive(); else if (tune == 1) breaker(); else horizon();
        mix();
    }

private:
    struct Bus { std::vector<float> l, r; };
    struct Patch
    {
        int osc; int uni; float spread;                   // 0 saw, 1 pulse, 2 triangle; voices and how far apart (cents)
        float cut, env, fall, res;                        // filter: resting place, how far the envelope opens it, how fast it closes
        float a, d, s, r;                                 // loudness: seconds, seconds, level, seconds
        float drive, vib, glide;
    };
    int bars_ = 0, n_ = 0; double step_ = 0; uint32_t seed_ = 1;
    Bus drum_, bass_, chord_, lead_; std::vector<float> duck_;

    float rnd() { seed_ = seed_ * 1664525u + 1013904223u; return (float)(seed_ >> 8) / 8388608.0f - 1; }
    static float hz(float midi) { return 440.0f * std::pow(2.0f, (midi - 69) / 12); }
    static float blep(float p, float d) { if (p < d) { p /= d; return p + p - p * p - 1; } if (p > 1 - d) { p = (p - 1) / d; return p * p + p + p + 1; } return 0; }

    float from_ = 0;
    void note(Bus& b, double at, double len, float midi, const Patch& p, float loud, float pan = 0)
    {
        const int start = (int)(at * step_), hold = (int)(len * step_), all = hold + (int)(p.r * kRate);
        float ph[7], de[7], pl[7]; const int u = p.uni < 1 ? 1 : p.uni;
        for (int i = 0; i < u; ++i) { ph[i] = (rnd() + 1) * 0.5f; const float k = u > 1 ? 2.0f * i / (u - 1) - 1 : 0; de[i] = std::pow(2.0f, k * p.spread / 1200); pl[i] = k * 0.8f; }
        const float f0 = hz(midi), f1 = p.glide > 0 && from_ > 0 ? hz(from_) : f0; from_ = midi;
        float env = 0, s1l = 0, s2l = 0, s1r = 0, s2r = 0, g = 0, a1 = 0, a2 = 0, a3 = 0; const float k = 2 - 1.9f * p.res, norm = loud / std::sqrt((float)u);
        const float fall = std::exp(-1.0f / (p.fall * kRate)), dec = std::exp(-1.0f / (p.d * kRate)), rel = std::exp(-5.0f / (p.r * kRate + 1)); float open = 1; bool up = true; float f = f0;
        const float gl = norm * (pan > 0 ? 1 - pan : 1), gr = norm * (pan < 0 ? 1 + pan : 1);
        for (int i = 0; i < all; ++i)
        {
            if (i < hold) { if (up) { env += 1.0f / (p.a * kRate + 1); if (env >= 1) { env = 1; up = false; } } else env = p.s + (env - p.s) * dec; } else env *= rel;
            if (!(i & 31))
            {
                const float t = (float)i / kRate; f = f0; if (p.glide > 0) f = f0 + (f1 - f0) * std::exp(-t / p.glide);
                if (p.vib > 0) f *= 1 + p.vib * std::sin(36 * t) * (t < 0.15f ? 0 : t < 0.4f ? (t - 0.15f) * 4 : 1);
                float c = p.cut + p.env * open; c = c > 17000 ? 17000 : c; g = std::tan(3.14159265f * c / kRate); a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2;
            }
            open *= fall; float l = 0, r = 0;
            for (int v = 0; v < u; ++v)
            {
                const float d = f * de[v] / kRate; ph[v] += d; if (ph[v] >= 1) ph[v] -= 1; const float q = ph[v]; float x;
                if (p.osc == 0) x = 2 * q - 1 - blep(q, d); else if (p.osc == 1) { float z = q + 0.65f; if (z >= 1) z -= 1; x = (q < 0.35f ? 0.8f : -0.8f) + 0.8f * (blep(q, d) - blep(z, d)); } else x = 4 * std::fabs(q - 0.5f) - 1;
                l += x * (1 - pl[v] * 0.7f); r += x * (1 + pl[v] * 0.7f);
            }
            float v3 = l - s2l, v1 = a1 * s1l + a2 * v3, v2 = s2l + a2 * s1l + a3 * v3; s1l = 2 * v1 - s1l; s2l = 2 * v2 - s2l; l = v2;
            v3 = r - s2r; v1 = a1 * s1r + a2 * v3; v2 = s2r + a2 * s1r + a3 * v3; s1r = 2 * v1 - s1r; s2r = 2 * v2 - s2r; r = v2;
            if (p.drive > 0) { l = std::tanh(l * p.drive); r = std::tanh(r * p.drive); }
            const size_t to = (size_t)((start + i) % n_); b.l[to] += l * env * gl; b.r[to] += r * env * gr;
        }
    }

    // --- drums
    template <class F> void hit(double at, float sec, float pan, F f) { const int s = (int)(at * step_), n = (int)(sec * kRate); for (int i = 0; i < n; ++i) { const float v = f((float)i / kRate) * (i > n - 300 ? (n - i) / 300.0f : 1); const size_t to = (size_t)((s + i) % n_); drum_.l[to] += v * (1 - (pan > 0 ? pan : 0)); drum_.r[to] += v * (1 + (pan < 0 ? pan : 0)); } }
    void kick(double at, float v = 1)
    {
        float ph = 0; hit(at, 0.30f, 0, [&](float t) { ph += (47 + 260 * std::exp(-t / 0.018f) + 60 * std::exp(-t / 0.07f)) / kRate; return v * 0.95f * std::tanh(1.8f * std::sin(6.2831853f * ph) * std::exp(-t / 0.13f)) + v * 0.25f * rnd() * std::exp(-t / 0.003f); });
        const int s = (int)(at * step_); for (int i = 0; i < (int)(3.2 * step_); ++i) { float& d = duck_[(size_t)((s + i) % n_)]; const float k = 1 - 0.72f * v * std::exp(-(float)i / kRate / 0.085f); d = k < d ? k : d; }
    }
    void snare(double at, float v = 1) { float lo = 0, hi = 0, ph = 0; hit(at, 0.26f, 0, [&](float t) { const float x = rnd(); lo += (x - lo) * 0.62f; hi += (lo - hi) * 0.13f; ph += (185 + 90 * std::exp(-t / 0.02f)) / kRate; return v * (0.72f * (lo - hi) * std::exp(-t / 0.075f) + 0.50f * std::sin(6.2831853f * ph) * std::exp(-t / 0.05f)); }); }
    void clap(double at, float v = 1) { float a = 0, b = 0; hit(at, 0.24f, 0.1f, [&](float t) { const float x = rnd(); a += (x - a) * 0.35f; b += (a - b) * 0.10f; const float e = t < 0.03f ? std::exp(-std::fmod(t, 0.0101f) / 0.004f) : std::exp(-(t - 0.03f) / 0.07f); return v * 1.1f * (a - b) * e; }); }
    void hat(double at, float v, bool open = false) { float a = 0, b = 0; hit(at, open ? 0.22f : 0.06f, 0.25f, [&](float t) { const float x = rnd(); a += (x - a) * 0.55f; const float h = x - a; b += (h - b) * 0.5f; return v * 0.42f * (h - b * 0.4f) * std::exp(-t / (open ? 0.075f : 0.016f)); }); }
    void crash(double at, float v = 1) { float a = 0; hit(at, 1.9f, -0.2f, [&](float t) { const float x = rnd(); a += (x - a) * 0.45f; return v * 0.30f * (x - a) * std::exp(-t / 0.55f); }); }
    void tom(double at, float f, float v = 1, float pan = 0) { float ph = 0; hit(at, 0.3f, pan, [&](float t) { ph += (f + f * 0.9f * std::exp(-t / 0.04f)) / kRate; return v * 0.7f * std::sin(6.2831853f * ph) * std::exp(-t / 0.11f) + v * 0.08f * rnd() * std::exp(-t / 0.02f); }); }
    void riser(double at, double len, float v) { float a = 0, b = 0; const float all = (float)(len * step_ / kRate); hit(at, all, 0, [&](float t) { const float k = t / all, x = rnd(), c = 0.05f + 0.6f * k * k; a += (x - a) * c; b += (a - b) * c * 0.3f; return v * (a - b) * k * k; }); }
    void beat(int bar, const char* k, const char* s, const char* h, const char* o, bool claps = false)      // x loud, o soft
    {
        for (int i = 0; i < 16; ++i)
        {
            const double at = bar * 16 + i;
            if (k[i] != '.') kick(at, k[i] == 'x' ? 1 : 0.7f);
            if (s[i] != '.') { snare(at, s[i] == 'x' ? 1 : 0.32f); if (claps && s[i] == 'x') clap(at, 0.6f); }
            if (h[i] != '.') hat(at, h[i] == 'x' ? 0.8f : 0.42f);
            if (o[i] != '.') hat(at, 0.7f, true);
        }
    }
    void fill(int bar) { static const float f[8] = { 220, 220, 175, 175, 140, 140, 105, 105 }; for (int i = 0; i < 8; ++i) { tom(bar * 16 + 8 + i, f[i], 0.9f, i / 5.0f - 0.7f); if (i & 1) snare(bar * 16 + 8 + i, 0.4f + 0.07f * i); } }

    static int pitch(const char* s) { static const int n[7] = { 9, 11, 0, 2, 4, 5, 7 }; int m = n[*s - 'A']; if (*++s == '#') { ++m; ++s; } return m + 12 * (*s - '0' + 1); }
    // "A4:3 -:1 ...": note and length in sixteenths, exactly one bar
    void line(Bus& b, int bar, const char* t, const Patch& p, float loud, float up = 0, float pan = 0)
    {
        double at = bar * 16; int sum = 0;
        while (*t) { const char* c = std::strchr(t, ':'); const int n = std::atoi(c + 1); if (*t != '-') note(b, at, n * 0.92, (float)pitch(t) + up, p, loud, pan); at += n; sum += n; while (*t && *t != ' ') ++t; while (*t == ' ') ++t; }
        if (sum != 16) ++bad;
    }

    // --- tune 0, OVERDRIVE: galloping bass, power chords, a heroic lead
    void overdrive()
    {
        static const float root[8] = { 33, 29, 36, 31, 33, 29, 38, 28 }; static const bool major[8] = { false, true, true, true, false, true, false, true };
        static const char* const tune[16] = {
            "A4:3 C5:3 E5:4 D5:2 C5:2 B4:2", "C5:6 A4:2 F4:4 A4:4", "G4:3 C5:3 E5:4 G5:4 E5:2", "D5:10 B4:2 C5:2 D5:2", "E5:3 A5:3 G5:4 E5:2 D5:2 C5:2", "A5:6 G5:2 F5:4 C5:4", "D5:3 F5:3 A5:4 G5:2 F5:2 D5:2", "E5:6 G#5:4 B5:6",
            "A5:6 B5:2 C6:4 B5:2 A5:2", "C6:3 A5:3 F5:4 G5:2 A5:4", "G5:6 E5:2 C5:4 E5:4", "B5:3 G5:3 D5:4 G5:2 B5:4", "C6:6 B5:2 A5:4 E5:4", "F5:3 A5:3 C6:4 A5:2 F5:4", "D6:4 C6:2 A5:2 F5:4 A5:4", "B5:4 G#5:4 E5:2 G#5:2 B5:4" };
        const Patch bass = { 0, 2, 14, 260, 2600, 0.05f, 0.45f, 0.002f, 0.10f, 0.35f, 0.02f, 1.6f, 0, 0 }, power = { 0, 5, 22, 900, 3200, 0.16f, 0.2f, 0.003f, 0.22f, 0.45f, 0.05f, 1.1f, 0, 0 };
        const Patch arp = { 1, 1, 0, 1500, 3000, 0.05f, 0.3f, 0.002f, 0.07f, 0.1f, 0.04f, 0, 0, 0 }, lead = { 0, 3, 13, 2300, 3200, 0.25f, 0.25f, 0.006f, 0.5f, 0.75f, 0.10f, 0.9f, 0.007f, 0.018f };
        for (int bar = 0; bar < 16; ++bar)
        {
            const float r = root[bar % 8]; const bool last = bar % 8 == 7;
            beat(bar, "x...x...x...x...", last ? "....x..........." : "....x..o....x...", "x.xxx.xxx.xxx.xx", "..x...x...x...x."); if (last) fill(bar); if (bar % 8 == 0) crash(bar * 16);
            for (int i = 0; i < 16; ++i) if ("x.xxx.xxx.xxx.xx"[i] == 'x') note(bass_, bar * 16 + i, 0.85, r + (i % 4 == 2 ? 12 : 0), bass, 0.50f);
            for (int i : { 0, 3, 6, 10, 13 }) for (float c : { 12.0f, 19.0f, 24.0f }) note(chord_, bar * 16 + i, i == 6 ? 3.4 : 2.3, r + c, power, 0.17f);
            const float third = major[bar % 8] ? 4.f : 3.f; const float ch[4] = { 0, third, 7, 12 };
            for (int i = 0; i < 16; ++i) note(chord_, bar * 16 + i, 0.8, r + 36 + ch[(i * 3) % 4] + (bar >= 8 && i % 8 > 3 ? 12 : 0), arp, 0.11f, i & 1 ? 0.6f : -0.6f);
            line(lead_, bar, tune[bar], lead, 0.30f); if (bar >= 8) line(lead_, bar, tune[bar], lead, 0.13f, -12, 0.4f);
        }
    }
    // --- tune 1, BREAKER: broken beat, a biting acid line, hard stabs
    void breaker()
    {
        const Patch sub = { 2, 1, 0, 300, 0, 0.1f, 0, 0.004f, 0.3f, 0.8f, 0.04f, 1.4f, 0, 0 }, stab = { 0, 7, 28, 700, 5200, 0.09f, 0.35f, 0.002f, 0.16f, 0.12f, 0.08f, 1.2f, 0, 0 }, lead = { 1, 2, 9, 2600, 2600, 0.12f, 0.2f, 0.004f, 0.3f, 0.55f, 0.06f, 1.0f, 0.006f, 0.03f };
        static const char* const acid[4] = { "A2:1 A2:1 A3:1 A2:1 -:1 C3:1 A2:1 G2:1 A2:1 -:1 D3:1 D#3:1 E3:1 A3:1 G3:1 E3:1", "A2:1 A2:1 A3:1 A2:1 -:1 C3:1 A2:1 G2:1 E3:1 D3:1 -:1 C3:1 D3:1 C3:1 A2:1 G2:1",
                                             "F2:1 F2:1 F3:1 F2:1 -:1 A2:1 C3:1 F3:1 F2:1 -:1 F3:1 E3:1 C3:1 A2:1 F2:1 A2:1", "G2:1 G2:1 G3:1 G2:1 -:1 B2:1 D3:1 G3:1 E2:1 -:1 E3:1 G#2:1 B2:1 D3:1 E3:1 G#3:1" };
        static const char* const tune[8] = { "-:2 A5:2 A5:1 -:1 G5:2 A5:2 C6:4 A5:2", "-:2 A5:2 A5:1 -:1 G5:2 E5:2 D5:2 E5:4", "-:2 F5:2 F5:1 -:1 E5:2 F5:2 A5:4 C6:2", "B5:3 A5:3 G5:2 G#5:4 E5:4", "-:2 A5:2 A5:1 -:1 C6:2 D6:2 E6:4 D6:2", "C6:3 A5:3 G5:2 A5:6 G5:2", "F5:2 A5:2 C6:2 F6:2 E6:4 C6:4", "D6:3 B5:3 G5:2 G#5:2 B5:2 E6:4" };
        for (int bar = 0; bar < 16; ++bar)
        {
            const bool turn = bar % 4 == 3; const float open = 0.5f - 0.5f * std::cos(bar * 6.2831853f / 16);
            beat(bar, turn ? "x.x...x...xx...." : "x.x.......xx....", turn ? "....x..o.o..x.xx" : "....x..o.o..x..o", "x.x.x.x.x.x.x.x.", "......x.......x.", true); if (bar % 8 == 0) crash(bar * 16); if (bar % 8 == 7) { riser(bar * 16, 16, 0.5f); fill(bar); }
            const Patch bite = { 0, 1, 0, 240 + 500 * open, 1800 + 3800 * open, 0.07f, 0.86f, 0.002f, 0.14f, 0.35f, 0.03f, 2.6f, 0, 0.025f }; line(bass_, bar, acid[bar % 4], bite, 0.33f);
            static const float root[4] = { 33, 33, 29, 31 }; for (int i : { 0, 3, 8, 11 }) note(bass_, bar * 16 + i, 2.4, root[bar % 4] + (bar % 4 == 3 && i > 7 ? -3 : 0), sub, 0.42f);
            static const float top[4][3] = { { 57, 60, 64 }, { 57, 60, 64 }, { 57, 60, 65 }, { 59, 62, 67 } }; for (int i : { 0, 3, 6, 11, 14 }) if (bar >= 4 || i == 0 || i == 3) for (int c = 0; c < 3; ++c) note(chord_, bar * 16 + i, 1.4, top[bar % 4][c] - (turn && i > 7 && c == 2 ? 3 : 0) - (turn && i > 7 && c == 0 ? 3 : 0) + 0, stab, 0.17f);
            if (bar >= 8) line(lead_, bar, tune[bar - 8], lead, 0.30f);
        }
    }
    // --- tune 2, HORIZON: rolling bass between the kicks, wide chopped chords, a long singing lead
    void horizon()
    {
        static const float root[8] = { 33, 29, 31, 28, 33, 29, 36, 31 }; static const float ch[8][4] = { { 57, 60, 64, 69 }, { 57, 60, 65, 69 }, { 55, 59, 62, 67 }, { 55, 59, 64, 67 }, { 57, 60, 64, 69 }, { 57, 60, 65, 69 }, { 55, 60, 64, 67 }, { 55, 59, 62, 67 } };
        static const char* const tune[16] = { "E5:8 A5:4 B5:4", "C6:6 B5:2 A5:8", "B5:6 A5:2 G5:4 D5:4", "E5:12 G5:4", "A5:8 E5:4 A5:4", "C6:6 D6:2 C6:4 A5:4", "G5:6 E5:2 G5:4 C6:4", "B5:12 A5:2 B5:2",
                                              "C6:4 E6:4 D6:4 C6:4", "A5:6 C6:2 F6:4 E6:4", "D6:6 B5:2 G5:4 B5:4", "G5:4 B5:4 E6:8", "E6:6 D6:2 C6:4 A5:4", "F6:6 E6:2 C6:4 A5:4", "G5:4 C6:4 E6:4 G6:4", "D6:6 B5:2 G5:2 A5:2 B5:4" };
        const Patch bass = { 0, 1, 0, 180, 1500, 0.045f, 0.35f, 0.002f, 0.09f, 0.4f, 0.02f, 1.8f, 0, 0 }, wide = { 0, 7, 26, 1700, 3000, 0.12f, 0.12f, 0.003f, 0.2f, 0.55f, 0.04f, 0, 0, 0 }, arp = { 0, 2, 10, 900, 4200, 0.06f, 0.5f, 0.002f, 0.09f, 0.08f, 0.05f, 0, 0, 0 }, lead = { 0, 5, 16, 3000, 2500, 0.4f, 0.15f, 0.012f, 0.6f, 0.8f, 0.16f, 0.7f, 0.008f, 0.03f };
        for (int bar = 0; bar < 16; ++bar)
        {
            const int c = bar % 8; const bool last = c == 7;
            beat(bar, last ? "x...x...x.x.x.xx" : "x...x...x...x...", "....x.......x...", "xoxoxoxoxoxoxoxo", "..x...x...x...x.", true); if (c == 0) crash(bar * 16); if (last) riser(bar * 16, 16, 0.6f);
            for (int i = 0; i < 16; ++i) if (i % 4) note(bass_, bar * 16 + i, 0.8, root[c] + (i % 4 == 3 && bar >= 8 ? 12 : 0), bass, 0.56f);
            for (int i = 0; i < 16; ++i) if ("x.xx.xx.x.xx.xx."[i] == 'x') for (int k = 0; k < 4; ++k) note(chord_, bar * 16 + i, 0.9, ch[c][k], wide, 0.12f);
            for (int i = 0; i < 16; ++i) note(chord_, bar * 16 + i, 0.8, ch[c][(i * 3) % 4] + 12 + (i % 8 > 4 ? 12 : 0), arp, 0.12f, i & 1 ? 0.7f : -0.7f);
            line(lead_, bar, tune[bar], lead, 0.30f); if (bar >= 8) line(lead_, bar, tune[bar], lead, 0.10f, -12, -0.4f);
        }
    }
    // --- the boss: the same band, but everything circles around A and B flat
    void bossTune(int tune)
    {
        static const char* const riff[4] = { "A2:1 A2:1 A3:1 A2:1 A2:1 A#2:1 A2:1 A2:1 A3:1 A2:1 A2:1 A#2:1 C3:1 A#2:1 A2:1 G2:1", "A2:1 A2:1 A3:1 A2:1 A2:1 A#2:1 A2:1 A2:1 D#3:1 D#3:1 D3:1 D3:1 C3:1 C3:1 A#2:1 A#2:1",
                                             "F2:1 F2:1 F3:1 F2:1 F2:1 F#2:1 F2:1 F2:1 F3:1 F2:1 F2:1 F#2:1 G#2:1 F#2:1 F2:1 F2:1", "E2:1 E2:1 E3:1 E2:1 E2:1 F2:1 E2:1 E2:1 G#2:1 G#2:1 B2:1 B2:1 D3:1 D3:1 F3:1 E3:1" };
        static const char* const alarm[8] = { "A5:2 A#5:2 A5:2 A#5:2 A5:4 E5:4", "D#5:4 D5:4 C5:4 A#4:4", "F5:2 F#5:2 F5:2 F#5:2 C6:4 A5:4", "G#5:4 B5:4 D6:4 F6:4", "E6:3 D#6:3 E6:2 D#6:2 C6:2 A5:4", "A#5:4 A5:4 D#5:4 E5:4", "C6:3 A5:3 F5:2 F#5:4 A5:4", "B5:2 D6:2 F6:2 G#6:2 E6:8" };
        const Patch bite = { 0, tune == 1 ? 1 : 2, 14, tune == 1 ? 500.f : 320.f, tune == 1 ? 4200.f : 2600.f, 0.06f, tune == 1 ? 0.84f : 0.45f, 0.002f, 0.12f, 0.4f, 0.02f, 2.4f, 0, 0 };
        const Patch power = { 0, 7, 24, 800, 3800, 0.14f, 0.2f, 0.003f, 0.25f, 0.4f, 0.06f, 1.4f, 0, 0 }, lead = { tune == 1 ? 1 : 0, 4, 18, 2400, 3500, 0.3f, 0.3f, 0.005f, 0.5f, 0.7f, 0.1f, 1.3f, 0.009f, 0.04f };
        static const float root[4] = { 33, 33, 29, 28 };
        for (int bar = 0; bar < 8; ++bar)
        {
            if (tune == 1) beat(bar, "x.xo..x.x.xo..x.", "....x..o.o..x..x", "xoxoxoxoxoxoxoxo", "..............x.", true); else beat(bar, bar & 1 ? "x.xxx.xxx.xxxxxx" : "x.xxx.xxx.xxx.xx", "....x.......x...", "x.x.x.x.x.x.x.x.", "..x...x...x...x.", tune == 2);
            if (bar % 4 == 0) crash(bar * 16); if (bar == 3 || bar == 7) fill(bar);
            line(bass_, bar, riff[bar % 4], bite, 0.46f);
            for (int i : { 0, 6, 12 }) for (float c : { 12.0f, 18.0f, 24.0f }) note(chord_, bar * 16 + i, i == 12 ? 3.5 : 4.5, root[bar % 4] + c + (i == 12 && bar % 4 < 3 ? 1 : 0), power, 0.18f);
            line(lead_, bar, alarm[bar], lead, 0.27f); line(lead_, bar, alarm[bar], lead, 0.12f, -12, 0.4f);
        }
    }

    // --- chords and bass make room for the kick; echo and room for chords and lead; then everything a bit louder than it should be
    void mix()
    {
        L.assign((size_t)n_, 0); R.assign((size_t)n_, 0);
        std::vector<float> sl((size_t)n_), sr((size_t)n_);
        for (int i = 0; i < n_; ++i)
        {
            const size_t k = (size_t)i; const float d = duck_[k], e = 0.45f + 0.55f * d;
            L[k] = drum_.l[k] * 0.95f + bass_.l[k] * d * 0.95f + chord_.l[k] * d + lead_.l[k] * e; R[k] = drum_.r[k] * 0.95f + bass_.r[k] * d * 0.95f + chord_.r[k] * d + lead_.r[k] * e;
            sl[k] = chord_.l[k] * d * 0.30f + lead_.l[k] * 0.55f + drum_.l[k] * 0.03f; sr[k] = chord_.r[k] * d * 0.30f + lead_.r[k] * 0.55f + drum_.r[k] * 0.03f;
        }
        const int dl = (int)(3 * step_), dr = (int)(4 * step_); std::vector<float> el((size_t)dl), er((size_t)dr); int a = 0, b = 0; float fl = 0, fr = 0;
        static const int len[4] = { 1687, 2053, 2389, 2777 }; std::vector<float> net[4]; int at[4] = {}; float low[4] = {}; for (int j = 0; j < 4; ++j) net[j].assign((size_t)len[j], 0);
        for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < n_; ++i)      // the first time round only fills the echoes
        {
            const size_t k = (size_t)i; const float ol = el[(size_t)a], orr = er[(size_t)b]; fl += (ol - fl) * 0.35f; fr += (orr - fr) * 0.35f;
            el[(size_t)a] = sl[k] + fr * 0.42f; er[(size_t)b] = sr[k] + fl * 0.42f; if (++a == dl) a = 0; if (++b == dr) b = 0;
            float o[4], sum = 0; for (int j = 0; j < 4; ++j) { low[j] += (net[j][(size_t)at[j]] - low[j]) * 0.45f; o[j] = low[j]; sum += o[j]; }
            const float in[4] = { sl[k] + ol * 0.3f, sr[k] + orr * 0.3f, sl[k], sr[k] }; for (int j = 0; j < 4; ++j) { net[j][(size_t)at[j]] = in[j] * 0.5f + (o[j] - sum * 0.5f) * 0.80f; if (++at[j] == len[j]) at[j] = 0; }
            if (pass) { L[k] += ol * 0.42f + (o[0] + o[2]) * 0.30f; R[k] += orr * 0.42f + (o[1] + o[3]) * 0.30f; }
        }
        for (std::vector<float>* v : { &L, &R })                                // brighter on top, less mud below
        {
            float a1 = 0, b1 = 0, c1 = 0; const float ka = 1 - std::exp(-6.2831853f * 2600 / kRate), kb = 1 - std::exp(-6.2831853f * 420 / kRate), kc = 1 - std::exp(-6.2831853f * 130 / kRate);
            for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < n_; ++i) { float& x = (*v)[(size_t)i]; a1 += (x - a1) * ka; b1 += (x - b1) * kb; c1 += (x - c1) * kc; if (pass) x += 1.3f * (x - a1) - 0.38f * (b1 - c1); }
        }
        double e = 0; for (int i = 0; i < n_; ++i) e += L[(size_t)i] * L[(size_t)i] + R[(size_t)i] * R[(size_t)i];
        const float g = 0.34f / (float)std::sqrt(e / (2 * n_) + 1e-12);      // all tunes equally loud
        float xl = 0, xr = 0, yl = 0, yr = 0; for (int pass = 0; pass < 2; ++pass) for (int i = 0; i < n_; ++i) { const size_t k = (size_t)i; const float l = std::tanh(L[k] * g) * 0.92f, r = std::tanh(R[k] * g) * 0.92f; yl = l - xl + 0.9965f * yl; yr = r - xr + 0.9965f * yr; xl = l; xr = r; if (pass) { L[k] = yl; R[k] = yr; } }
    }
};

} // namespace space
