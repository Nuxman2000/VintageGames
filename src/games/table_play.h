// table_play.h - rules, music and sounds of the draft in one class; used by the browser page and by the test
#pragma once
#include "pinball_game.h"
#include "beat.h"
#include <algorithm>

namespace pinball {

// The new style: disco in A minor, four on the floor, the bass jumps in octaves
constexpr beat::Style kDisco = { 118.0f, 0.0f, false, { 0x1111, 0x5111 }, 0x5555, 0x4444, 0x1010, 0x2448,
    { { 33, 0, 45, 33, 0, 45, 33, 0, 33, 0, 45, 33, 0, 45, 43, 45 }, { 38, 0, 50, 38, 0, 50, 38, 0, 38, 0, 50, 38, 0, 50, 48, 50 }, { 41, 0, 53, 41, 0, 53, 41, 0, 41, 0, 53, 41, 0, 48, 45, 48 }, { 40, 0, 52, 40, 0, 52, 40, 0, 40, 0, 52, 40, 44, 0, 47, 50 } },
    { { 55, 60, 64, 67 }, { 54, 60, 64, 69 }, { 53, 57, 60, 64 }, { 56, 59, 62, 64 } },
    { { 76, 0, 0, 74, 0, 0, 72, 0, 74, 0, 72, 0, 69, 0, 0, 0 }, { 0, 0, 69, 72, 0, 74, 0, 0, 78, 0, 0, 76, 0, 74, 0, 0 }, { 77, 0, 0, 76, 0, 0, 72, 0, 69, 0, 72, 0, 76, 0, 0, 0 }, { 0, 0, 71, 74, 0, 76, 0, 0, 80, 0, 0, 0, 83, 0, 0, 0 } },
    { { 3, 0, 0, 3, 0, 0, 2, 0, 2, 0, 2, 0, 5, 0, 0, 0 }, { 0, 0, 1, 2, 0, 3, 0, 0, 3, 0, 0, 2, 0, 3, 0, 0 }, { 3, 0, 0, 3, 0, 0, 2, 0, 2, 0, 2, 0, 5, 0, 0, 0 }, { 0, 0, 1, 2, 0, 3, 0, 0, 4, 0, 0, 0, 4, 0, 0, 0 } } };

// The quiet one: the same chords, but slow and with a swing, a round bass that leaves room, a tune with long notes, no four on the floor
constexpr beat::Style kMellow = { 84.0f, 0.24f, true, { 0x0401, 0x0481 }, 0x5555, 0x4000, 0x1010, 0x0081,
    { { 33, 0, 0, 0, 0, 0, 0, 33, 0, 0, 40, 0, 0, 0, 43, 0 }, { 38, 0, 0, 0, 0, 0, 0, 38, 0, 0, 45, 0, 0, 0, 42, 0 }, { 41, 0, 0, 0, 0, 0, 0, 41, 0, 0, 48, 0, 0, 0, 45, 0 }, { 40, 0, 0, 0, 0, 0, 0, 40, 0, 0, 47, 0, 0, 0, 44, 0 } },
    { { 55, 60, 64, 67 }, { 54, 60, 64, 69 }, { 53, 57, 60, 64 }, { 56, 59, 62, 64 } },
    { { 76, 0, 0, 0, 0, 0, 72, 0, 74, 0, 0, 0, 69, 0, 0, 0 }, { 0, 0, 72, 0, 74, 0, 0, 0, 78, 0, 0, 0, 76, 0, 0, 0 }, { 77, 0, 0, 0, 0, 0, 76, 0, 72, 0, 0, 0, 69, 0, 0, 0 }, { 0, 0, 71, 0, 74, 0, 0, 0, 80, 0, 0, 0, 0, 0, 0, 0 } },
    { { 5, 0, 0, 0, 0, 0, 2, 0, 4, 0, 0, 0, 5, 0, 0, 0 }, { 0, 0, 2, 0, 4, 0, 0, 0, 4, 0, 0, 0, 4, 0, 0, 0 }, { 5, 0, 0, 0, 0, 0, 2, 0, 4, 0, 0, 0, 5, 0, 0, 0 }, { 0, 0, 2, 0, 4, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 0 } } };

struct Play
{
    Game game; beat::Track track; beat::Drums hits; beat::Lounge bells; int style = 3, music = 1, bass = 0, kick = 1; float loud = 1;       /* loud: of the music; kick: 0 as before, 1 felt, 2 brush, 3 none */ float lowL = 0, lowR = 0; float lead = 0, tick2 = 0; int events = 0;
    const beat::Style& look() const { return style == 3 ? kMellow : style == 2 ? kDisco : beat::kStyle[style]; }
    void prepare(float sr) { track.prepare(sr); hits.prepare(sr); bells.prepare(sr); }
    float beatNow() const { return (float)std::fmod(track.at, 16.0) / 4; }

    // One picture: some small steps; returns everything that happened
    template <class Each> int run(float dt, float speed, Each each)
    {
        int all = 0; const int n = std::max(1, (int)std::ceil(dt * 500)); const float t = dt / (float)n;
        for (int i = 0; i < n; ++i) { const int e = game.tick(t * speed); hear(e); each(e, t); all |= e; if (lead > 0) lead -= t; }
        return all;
    }
    // The music runs with the sound, not with the pictures
    // bass: 0 light, 1 medium, 2 full; a low shelf over everything, so that the kick is held back as well as the bass line
    void sound(float* l, float* r, int n, float sr)
    {
        track.kickKind(kick > 2 ? 1 : kick); hits.kind = kick ? 1 : 0;       // the bumper KICK is never a club kick beside a soft one
        const float cut = bass == 0 ? 0.75f : bass == 1 ? 0.45f : 0.0f, slow = 1 - std::exp(-6.2832f * 190.0f / sr);
        for (int i = 0; i < n; ++i)
        {
            if (i % 64 == 0)
            {
                const bool all = game.multi || game.party > 0, idle = game.state != State::Play; float loud[beat::kLayers];
                for (int k = 0; k < beat::kLayers; ++k) loud[k] = game.tilt ? 0.0f : idle ? (k < 4 ? 0.8f : 0) : all || k < game.layers || (k == 5 && lead > 0) || (k == 3 && game.combo > 1) ? 1.0f : 0.0f;
                loud[3] *= style == 2 ? 0.50f : 0.72f; loud[0] *= kick > 2 ? 0.0f : 0.80f; if (style == 3) { loud[1] *= 0.75f; loud[2] *= 0.55f; loud[3] *= 0.65f; }       // the bass stays behind the other layers
                track.step(look(), look().bpm, 64 / sr, loud, all);
            }
            float a = 0, b = 0, c = 0, d = 0; track.next(a, b); if (!music) a = b = 0; bells.next(c, d); const float h = hits.next();
            const float x = a * 0.62f * this->loud + c + h * 0.8f, y = b * 0.62f * this->loud + d + h * 0.8f; lowL += slow * (x - lowL); lowR += slow * (y - lowR);
            l[i] = std::tanh((x - cut * lowL) * 0.95f); r[i] = std::tanh((y - cut * lowR) * 0.95f);
        }
    }
    void run(const int* notes, int n, float gap, float loud) { for (int i = 0; i < n; ++i) bells.ring(440.0f * std::pow(2.0f, (float)(notes[i] - 69) / 12.0f), gap * (float)i, loud, 0.35f); }
    void hear(int e)
    {
        if (!e) return; const float s = 60 / look().bpm / 4; static const int up[8] = { 69, 72, 76, 79, 81, 84, 88, 91 }, fall[4] = { 76, 72, 69, 64 };
        if (e & kKick) hits.hitKick(0.9f); if (e & kClap) hits.hitClap(0.55f); if (e & kHat) hits.open = 0.45f; if (e & kTom) hits.hitSkin(130, 0.7f); if (e & kConga) hits.hitSkin(210, 0.6f); if (e & kSlingHit) { if (game.slingHit[2] > 0.17f) { bells.ring(845, 0, 0.11f, 0.07f); bells.ring(562, 0, 0.11f, 0.09f); } else hits.hitSkin(320, 0.35f); }
        if (e & (kTarget | kLane | kVibe)) run(up + 4, 1, s, 0.16f); if (e & kOnRamp) bells.air(0.30f, 0.9f, 0.08f, 0.5f); if (e & kTubeUp) bells.air(0.30f, 0.7f, 0.05f, 0.6f); if (e & kTunnelIn) { bells.air(0.35f, 0.8f, 0.6f, 0.06f); run(up, 3, s, 0.13f); }
        if (e & (kRampDone | kOrbit)) { run(up + std::min(3, game.combo), 4, s, 0.14f); lead = 5; } if (e & kLockIn) run(up, 5, s, 0.14f); if (e & kLockOut) hits.hitClap(0.5f); if (e & (kLayerWon | kTargetsDone | kLanesDone | kVibeDone | kJackpot | kMulti)) { run(up, 8, s, 0.15f); track.fill = 4; lead = 8; }
        if (e & (kLost | kTilted)) run(fall, 4, 2 * s, 0.2f); if (e & kShoot) bells.air(0.25f, 0.4f, 0.5f, 0.1f); if (e & kSaved) run(up + 2, 2, s, 0.15f); if (e & kNudged) hits.hitSkin(80, 0.5f);
    }
};

// A player for the demo and the test: hits when a ball is about to leave a flipper
struct Robot
{
    float hold[2] = {}, wait = 0, aim[2] = { 0.7f, 0.7f }, pull = 0; uint32_t dice = 5;
    float rnd() { dice = dice * 1664525u + 1013904223u; return (float)(dice >> 8) / 16777216.0f; }
    void step(Game& g, float dt)
    {
        if (g.state != State::Play) return;
        if (g.pulling) { if ((pull -= dt) <= 0) g.action(false); } else if (g.waitingBall() >= 0) { if ((wait += dt) > 0.7f) { wait = 0; pull = 0.1f + 0.8f * rnd(); g.action(true); } }
        for (const Ball& b : g.ball) if (Game::outlane(b) >= 0 && g.magnet[Game::outlane(b)] && b.vy > 0) { g.action(true); break; }
        for (int s = 0; s < 2; ++s)
        {
            if (hold[s] > 0) { if ((hold[s] -= dt) <= 0) g.flipper(s, false); continue; }
            for (int f = 0; f < kNumFlips; ++f) { const Flip& q = kFlips[f]; if (q.side != s) continue; for (const Ball& b : g.ball) { if (b.where != Where::Table) continue; const float way = s ? -1.0f : 1.0f, x = (b.x - q.x) * way, line = q.y + x * std::tan(q.down); if (x > q.length * aim[s] && x < q.length + 14 && b.y > line - 34 && b.y < line + 10 && b.vy > -60) { g.flipper(s, true); hold[s] = 0.18f; aim[s] = 0.35f + 0.55f * rnd(); goto next; } } }
            next:;
        }
    }
};

} // namespace pinball
