// belt_play.h - Beat Belt with its band and its noises (rules in belt_game.h, sounds in beat.h, sounds unchanged from the plugin).
// play(dt) moves the game, music(dt) the band, sample() gives one sample. Robot plays by itself for the demo.
#pragma once
#include <initializer_list>
#include "beat.h"
#include "belt_game.h"

namespace belt {

struct Shown                                    // all that the picture has to know
{
    Game  g;
    bool  running = false, known = false;
    float comboLeft = 0;
    int   combo = 0;                            // 1-3: x 3, x 5, x 8 is shown
};

struct Play : Shown
{
    beat::Track  track;
    beat::Drums  hits;
    beat::Lounge lounge;
    int   style = 0, events = 0;                // events since the last picture
    bool  musicOn = true;
    float loud = 1;                             // of the music
    float wait = 0, sr = 44100;

    void prepare(float rate) { sr = rate; track.prepare(sr); hits.prepare(sr); lounge.prepare(sr); }
    void start(uint32_t seed) { g.start(seed); known = running = true; track.silence(); track.at = 0; comboLeft = 0; }
    const beat::Style& look() const { return beat::kStyle[style]; }
    float tone(int n) const { return 440.0f * std::pow(2.0f, (float)(look().chord[track.bar()][n % 4] + 12 * (n / 4) - 69 + 12) / 12.0f); }
    void bell(int n, float later, float loud, float decay) { lounge.ring(0.5f * tone(n), later, loud, decay); }
    void run(std::initializer_list<int> notes, float apart, float loud, float decay) { float t = 0; for (int n : notes) { bell(n, t, loud, decay); t += apart; } }

    int play(float dt, float speed)
    {
        if (wait > 0) wait -= dt;
        if (comboLeft > 0) comboLeft -= dt;
        if (!running) return 0;
        const int e = g.tick(dt, speed); hear(e); return e;
    }
    void music(float dt)
    {
        if (!running) return;
        float on[kColours]; for (int c = 0; c < kColours; ++c) on[c] = std::fmin(1.0f, g.life[c]);
        const float loud[beat::kLayers] = { on[0], std::fmax(0.4f, on[0]), on[0], on[1], on[2], on[3] };
        track.step(look(), look().bpm, dt, loud, false);
    }
    void sample(float& l, float& r)
    {
        float bl, br, vl = 0, vr = 0; track.next(bl, br); lounge.next(vl, vr); const float d = 0.55f * hits.next();
        const float want = musicOn && running ? 0.55f * loud : 0.0f; gain_ += (want - gain_) * 0.0005f;
        l = soft(bl * gain_ + 0.5f * (d + 1.3f * vl)); r = soft(br * gain_ + 0.5f * (d + 1.3f * vr));
    }

private:
    float gain_ = 0;
    static float soft(float x) { return x > 1.5f ? 1.0f : x < -1.5f ? -1.0f : x - 0.148148f * x * x * x; }
    void hear(int e)
    {
        events |= e;
        if (e & kCaught)                        // every colour sounds like its instrument
        {
            if (g.caught == 1) hits.hitSkin(150.0f, 0.5f);
            if (g.caught == 2) bell(0, 0, 0.34f, 0.7f);
            if (g.caught == 3) { bell(2, 0, 0.18f, 0.6f); bell(3, 0, 0.18f, 0.6f); }
            if (g.caught == 4) bell(6, 0, 0.24f, 0.6f);
            if (g.caught == kJoker) run({ 4, 7 }, 0.06f, 0.20f, 0.6f);
        }
        if (e & kMissed) { hits.hitSkin(58.0f, 0.8f); lounge.air(0.9f, 0.35f, 0.20f, 0.03f); }
        if (e & kSet)
        {
            track.fill = 3;
            if (g.chain > 1) { comboLeft = 1.4f; combo = std::min(g.chain - 1, 3); run({ 0, 2, 4, 5, 6, 7, 6, 7 }, 0.05f, 0.27f, 1.1f); }
            else if (e & kFullBand) run({ 0, 1, 2, 3, 4, 5, 6, 7 }, 0.06f, 0.25f, 1.1f);
            else run({ 2, 4, 5, 6 }, 0.07f, 0.25f, 0.8f);
        }
        if (e & kLevelUp) run({ 4, 6 }, 0.10f, 0.22f, 0.7f);
        if (e & kLost) { run({ 5, 4, 2, 1, 0 }, 0.24f, 0.28f, 1.3f); running = false; wait = 1.2f; }
    }
};

// Looks for the best stack for the pad on its way
struct Robot
{
    int seen = -1, goal = 3;
    static float worth(const Game& g, int s, int c)
    {
        const int h = g.height[s]; if (h > kHigh) return -1000; float v = -1.2f * (float)h * (h > 5 ? 2 : 1); auto fits = [&](int s2, int y) { if (s2 < 0 || s2 >= kStacks || y < 0 || y >= g.height[s2]) return false; const int p = g.pile[s2][y]; return p == c || p == kJoker || c == kJoker; };
        int run = 0; while (fits(s, h - 1 - run)) ++run; v += run >= 3 ? 60 : run * 6;
        for (int o : { -1, 1 }) { const int n = (int)fits(s + o, h) + (int)fits(s + o, h - 1) + (int)fits(s, h - 1); v += n == 3 ? 50 : n * 2; }
        int row = 0; for (int o = 0; o < kStacks; ++o) row += o != s && fits(o, h); v += row == 3 ? 55 : row * 1.5f;
        if (h && !run) v -= 4; return v;
    }
    void step(Play& p)
    {
        Game& g = p.g; if (!g.colour) { seen = -1; return; }
        if (seen != g.pads)
        {
            seen = g.pads; float best = -1e9f; for (int s = 0; s < kStacks; ++s) { const int at = g.lane + kStacks - 1 - s; const float v = worth(g, s, g.colour) - 0.4f * std::fabs((float)(at - g.sled)); if (v > best) { best = v; goal = at; } }
        }
        g.sled = goal;
    }
};

} // namespace belt
