// game_sound.h - the noises of the games (audio thread) and the music that is calculated beside them (music thread)
#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>
#undef far
#include "games/breakout_music.h"
#include "games/space_music.h"

constexpr float kMusicRate = 44100.0f;

// Short tones and hisses, up to 32 at the same time. Everything glides evenly in the ear: a factor for every sample.
class Noises
{
public:
    enum Wave { Square, Sine, Triangle, Saw, Hiss };
    void prepare(float sr) { sr_ = sr; for (Voice& v : voice_) v.left = 0; }
    void clear() { for (Voice& v : voice_) v.left = 0; }

    void tone(float hz, float len, float loud, Wave w = Square, float to = 0, float cut = 0, float wait = 0)
    {
        Voice& v = pick(); const float n = std::fmax(1, len * sr_); v = Voice();
        v.wave = w; v.left = (int)n; v.wait = (int)(wait * sr_); v.step = hz / sr_; v.glide = to > 0 ? std::pow(std::fmax(20, to) / hz, 1 / n) : 1;
        v.loud = loud; v.fade = std::pow(0.001f / std::fmax(0.002f, loud), 1 / n); v.a = cut > 0 ? coef(cut) : 1;
    }
    void hiss(float len, float loud, float cut, bool low = false)      // low: a thud whose filter closes; else only the top
    {
        Voice& v = pick(); const float n = std::fmax(1, len * sr_); v = Voice();
        v.wave = Hiss; v.left = (int)n; v.loud = loud; v.fade = std::pow(0.001f / std::fmax(0.002f, loud), 1 / n); v.high = !low; v.a = coef(cut); v.close = low ? std::pow(80 / cut, 1 / n) : 1;
    }

    void add(float* l, float* r, int n, float gain)
    {
        for (Voice& v : voice_)
        {
            if (v.left <= 0) continue;
            for (int i = 0; i < n && v.left > 0; ++i)
            {
                if (v.wait > 0) { --v.wait; continue; }
                float x;
                if (v.wave == Hiss) { dice_ = dice_ * 1664525u + 1013904223u; x = (float)(int32_t)dice_ * 4.6566e-10f; }
                else
                {
                    const float p = v.at, d = v.step;
                    if (v.wave == Sine) { const float q = 2 * p - 1; x = -4 * q * (1 - std::fabs(q)); }
                    else if (v.wave == Triangle) x = 1 - 4 * std::fabs(p - 0.5f);
                    else if (v.wave == Saw) x = 2 * p - 1 - blep(p, d);
                    else { const float h = p < 0.5f ? p + 0.5f : p - 0.5f; x = (p < 0.5f ? 1.0f : -1.0f) + blep(p, d) - blep(h, d); }
                    v.at += d; if (v.at >= 1) v.at -= 1; v.step *= v.glide;
                }
                if (v.a < 1) { v.z1 += (x - v.z1) * v.a; v.z2 += (v.z1 - v.z2) * v.a; x = v.high ? x - v.z1 : v.z2; v.a *= v.close; }
                x *= v.loud * gain; v.loud *= v.fade; --v.left; l[i] += x; r[i] += x;
            }
        }
    }

private:
    struct Voice { Wave wave = Sine; int left = 0, wait = 0; float at = 0, step = 0, glide = 1, loud = 0, fade = 1, a = 1, close = 1, z1 = 0, z2 = 0; bool high = false; } voice_[32];
    float sr_ = 44100; uint32_t dice_ = 7;
    float coef(float hz) const { return 1 - std::exp(-6.2832f * std::fmin(hz, 0.45f * sr_) / sr_); }
    static float blep(float p, float d) { if (p < d) { const float t = p / d; return t + t - t * t - 1; } if (p > 1 - d) { const float t = (p - 1) / d; return t * t + t + t + 1; } return 0; }
    Voice& pick() { Voice* v = &voice_[0]; for (Voice& o : voice_) { if (o.left <= 0) return o; if (o.left < v->left) v = &o; } return *v; }
};

// The endless music: one thread calculates the next part (17 s) while the sound thread plays the one before it
class EndlessPlayer
{
public:
    void seed(uint32_t s) { seed_ = s; }

    // --- music thread; does a little and returns true, or false when there is nothing to do
    bool work()
    {
        const int want = wanted(); if (want < 0) return false;
        if (!band_) band_ = std::make_unique<breakout::Endless>();
        if (making_ != want) { band_->begin(seed_, want); making_ = want; return true; }
        if (!band_->work()) return true;
        Part& p = part_[want % 3]; const int n = band_->length(); p.x.resize((size_t)n * 2);
        for (int i = 0; i < n; ++i) for (int c = 0; c < 2; ++c) { const float v = band_->out[0][c][(size_t)i] + band_->out[1][c][(size_t)i] + band_->out[2][c][(size_t)i]; p.x[(size_t)(2 * i + c)] = (int16_t)(8000 * (v < -4 ? -4 : v > 4 ? 4 : v)); }
        p.length = n; p.number.store(want, std::memory_order_release); making_ = -1; return true;
    }
    bool ready() const { return part_[playing_ % 3].number.load(std::memory_order_acquire) == playing_; }

    // --- sound thread
    void add(float* l, float* r, int n, float gain, bool on, bool open)
    {
        const float to = on ? gain : 0;
        for (int i = 0; i < n; ++i)
        {
            float x[2] = { 0, 0 }; level_ += (to - level_) * 0.0006f; dull_ += ((open ? 1.0f : 0.09f) - dull_) * 0.0002f;
            if (on || level_ > 1e-4f)
            {
                const int now = playing_; take(part_[now % 3], now, at_, x); if (now > 0) take(part_[(now - 1) % 3], now - 1, at_ + kPart, x);
                if (part_[now % 3].number.load(std::memory_order_acquire) == now || at_ > 0)
                {
                    if (at_ < kPart) ++at_;                                     // the next part is not ready: wait at the end of this one
                    if (at_ >= kPart && part_[(now + 1) % 3].number.load(std::memory_order_acquire) == now + 1) { at_ = 0; playing_ = now + 1; }
                }
            }
            for (int c = 0; c < 2; ++c) { a_[c] += (x[c] - a_[c]) * dull_; b_[c] += (a_[c] - b_[c]) * dull_; x[c] = b_[c]; }
            l[i] += x[0] * level_; r[i] += x[1] * level_;
        }
    }
    // the notes that fit now
    void tones(int* five) { notes_.tones(seed_, playing_, at_ * 8 / kPart % 8, five); }
    int part() const { return playing_; }

private:
    static constexpr int kPart = (int)(breakout::kPartBars * 16 * 60.0 / breakout::kMusicBpm / 4 * 44100);
    struct Part { std::vector<int16_t> x; int length = 0; std::atomic<int> number{ -1 }; } part_[3];
    static void take(const Part& p, int number, int at, float* x) { if (p.number.load(std::memory_order_acquire) != number || at >= p.length) return; x[0] += (float)p.x[(size_t)at * 2] * 1.25e-4f; x[1] += (float)p.x[(size_t)at * 2 + 1] * 1.25e-4f; }
    // this part or the next one; the box of the next one was that of the part before the last one, nobody listens to it any more
    int wanted() const { const int now = playing_; for (int k = now; k <= now + 1; ++k) if (part_[k % 3].number.load(std::memory_order_acquire) != k) return k; return -1; }
    std::unique_ptr<breakout::Endless> band_; breakout::Endless notes_; int making_ = -1; uint32_t seed_ = 1;
    std::atomic<int> playing_{ 0 }; int at_ = 0; float level_ = 0, dull_ = 0.09f, a_[2] = {}, b_[2] = {};
};

// Astro Slay: one tune, and a second version for the boss that runs along and is faded in
class LoopPlayer
{
public:
    bool work() { const int k = ready_; if (k >= 2) return false; space::Music m; m.make(0, k == 1); l_[k] = std::move(m.L); r_[k] = std::move(m.R); ready_ = k + 1; return true; }
    bool ready() const { return ready_ >= 2; }
    void add(float* l, float* r, int n, float gain, bool on, bool boss, double song)
    {
        if (ready_ < 2) return; const int size = (int)l_[0].size(), size2 = (int)l_[1].size(); const double want = song * kMusicRate; if (std::fabs(at_ - want) > 2200) at_ = want;
        for (int i = 0; i < n; ++i)
        {
            level_ += ((on ? gain : 0) - level_) * 0.0008f; mix_ += ((boss ? 1.0f : 0.0f) - mix_) * 0.0002f; if (level_ < 1e-4f && !on) continue;
            const size_t p = (size_t)((int64_t)at_ % size), q = (size_t)((int64_t)at_ % size2); l[i] += (l_[0][p] * (1 - mix_) + l_[1][q] * mix_) * level_; r[i] += (r_[0][p] * (1 - mix_) + r_[1][q] * mix_) * level_; if (on) at_ += 1;
        }
    }
private:
    std::vector<float> l_[2], r_[2]; std::atomic<int> ready_{ 0 }; double at_ = 0; float level_ = 0, mix_ = 0;
};
