// synth.h - voices and drums that are calculated (shared with the music of ASTRO SLAY)
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <vector>

namespace breakout {

constexpr int kRate = 44100;

class Synth
{
protected:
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

};

} // namespace breakout
