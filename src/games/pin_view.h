// pin_view.h - draws the table live: calculated pictures, one for every group of lamps, and the balls between them.
//
//   table (+ flippers and targets, exchanged when they move) + lamps -> record label -> balls on the table with shadow and mirror
//   -> ramps and wires above them -> balls on the ramps -> sparks, spots of the mirror ball
// Every ball pixel has a depth, so that walls, bumpers and wires cover it correctly. No allocation after load().
#pragma once
#include "pinball_game.h"
#include <algorithm>
#include <cstring>
#include <vector>

namespace pinball {

constexpr int VW = 748, VH = 522;
enum Light { L_KICK = 2, L_CLAP, L_HAT, L_TOM, L_CONGA, L_TUNNEL, L_LOCK, L_LEFT, L_RIGHT, L_SLING0, L_SLING1, L_PARTY0, L_PARTY1, L_TUBE, L_BELL, kLights };

class View
{
public:
    uint32_t px[VW * VH] = {};                  // 0xRRGGBB
    float lamp[kLights] = {};                   // brightness now, 0-1
    bool  effects = true;
    int   popup = 0; float popupX = 0, popupY = 0;      // points that were just won, for the text outside

    bool load(const uint8_t* d, size_t size)
    {
        base_.assign(VW * VH * 3, 0); depth_.assign(VW * VH, 65535); size_t at = 0;
        while (at + 32 <= size)
        {
            int32_t q[8]; std::memcpy(q, d + at, 32); at += 32; Piece p; p.owner = q[1]; p.frame = q[2]; p.group = q[3]; p.x = q[4]; p.y = q[5]; p.w = q[6]; p.h = q[7]; p.d = d + at; static const int each[6] = { 5, 6, 3, 3, 3, 1 }; if (q[0] < 0 || q[0] > 5) return false; at += (size_t)(p.w * p.h * each[q[0]]); if (at > size) return false;
            if (q[0] == 0 && p.owner < 0) table_ = p; else if (q[0] == 1) upper_ = p; else if (q[0] == 2 && p.owner < 0) { low_[p.group] = p; copy_[p.group].assign(p.d, p.d + p.w * p.h * 3); } else if (q[0] == 3) high_[p.group] = p; else if (q[0] == 4) label_ = p.d; else if (q[0] == 5) letters_ = p.d; else patch_.push_back(q[0] == 2 ? light(p) : p);
        }
        if (!table_.d || !upper_.d) return false; put(table_); for (int i = 0; i < 6; ++i) shown_[i] = 0;
        for (int l = L_KICK; l < kLights; ++l) { mask(low_[l]); mask(high_[l]); }
        for (const Piece& q : patch_) if (q.lit && low_[q.group].d) { Piece& l = low_[q.group]; for (int y = std::max(q.y, l.y); y < std::min(q.y + q.h, l.y + l.h); ++y) for (int x = std::max(q.x, l.x); x < std::min(q.x + q.w, l.x + l.w); ++x) { const uint8_t* s = q.d + ((y - q.y) * q.w + x - q.x) * 3; if (s[0] > 3 || s[1] > 3 || s[2] > 3) l.on[(size_t)((y - l.y) / 16 * l.across + (x - l.x) / 16)] = 1; } }
        // rows of the upper picture that have something: from, to
        for (int y = 0; y < VH; ++y) { from_[y] = VW; to_[y] = 0; for (int x = 0; x < VW; ++x) if (upper_.d[(y * VW + x) * 6 + 3]) { from_[y] = std::min(from_[y], x); to_[y] = x + 1; } }
        return true;
    }

    // after every tick() of the game
    void follow(const Game& g, int e, float dt)
    {
        const float fast = 1 - std::fmin(1.0f, dt / 0.16f), slow = 1 - std::fmin(1.0f, dt / 0.45f); for (int i = L_KICK; i <= L_CONGA; ++i) flash_[i] *= fast; for (int i = L_TUNNEL; i < L_BELL; ++i) flash_[i] *= slow; flash_[L_BELL] *= fast; flash_[L_SLING0] *= fast; flash_[L_SLING1] *= fast;
        for (Spark& s : spark_) if (s.left > 0) { s.left -= dt; s.vz -= 420 * dt; s.x += s.vx * dt; s.y += s.vy * dt; s.z += s.vz * dt; if (s.z < 0) { s.z = 0; s.vz *= -0.4f; } }
        time_ += dt; if (popupLeft_ > 0 && (popupLeft_ -= dt) <= 0) popup = 0;
        if (!e) return;
        static const int bit[5] = { kKick, kClap, kHat, kTom, kConga }; 
        for (int i = 0; i < 5; ++i) if (e & bit[i]) { const bool big = i < 3; flash_[L_KICK + i] = big ? 1.25f : 0.50f; static const uint32_t c[5] = { 0xFF5040, 0xFFA030, 0x40E8FF, 0xFF50A0, 0xB0FF50 }; burst(kBumperAt[i][0], kBumperAt[i][1], (big ? kDeckH : 0) + 20, c[i], big ? 12 : 4, big ? 1.0f : 0.45f); }
        if (e & kSlingHit) for (int i = 0; i < 2; ++i) if (g.slingHit[i] > 0.1f) { flash_[L_SLING0 + i] = 1.3f; }
        if ((e & kSlingHit) && g.slingHit[2] > 0.17f) { flash_[L_BELL] = 0.9f; burst((kKicker.x0 + kKicker.x1) / 2 - 8, (kKicker.y0 + kKicker.y1) / 2, 16, 0xFFD050, 4, 0.5f); }
        if (e & kOnRamp) for (const Ball& b : g.ball) if (b.where == Where::Ramp && b.ramp < 2) flash_[L_LEFT + b.ramp] = 1.2f;
        if (e & kRampDone) { flash_[L_LEFT] = flash_[L_RIGHT] = 1.2f; tell(5000, 380, 300); }
        if ((e & kTunnelIn) && (e & kRampDone)) burst(kRecordX + 132, kRecordY + 72, 20, 0x40E8FF, 26);
        else if (e & kTunnelIn) { flash_[L_TUNNEL] = 1.6f; tell(3000, 270, 320); burst(262, 330, 14, 0x40E8FF, 26); }
        if (e & kLockIn) { flash_[L_LOCK] = 1.6f; tell(5000, kLockX, 280); burst(kLockX, 262, 14, 0xFFB030, 26); }
        if (e & kLockOut) { flash_[L_LOCK] = 1.4f; burst(kLockX, 268, 10, 0xFFB030, 30); }
        if (e & kTubeUp) flash_[L_TUBE] = 1.4f;
        if (e & kOrbit) tell(3000, 660, 130);
        if (e & kTargetsDone) tell(10000, 119, 290);
        if (e & kVibeDone) tell(20000, kMid, 330);
        if (e & kJackpot) { tell(25000, kMid, 330); for (int i = L_KICK; i < kLights; ++i) flash_[i] = 1.3f; for (int k = 0; k < 5; ++k) burst(300 + 85.0f * (float)k, 320, 30, k & 1 ? 0xFF50A0 : 0xFFD040, 18); }
        if (e & (kLayerWon | kMulti | kVibeDone | kTargetsDone | kLanesDone)) { sweep_ = 1.2f; for (int i = L_KICK; i < kLights; ++i) flash_[i] = std::fmax(flash_[i], 0.9f); }
    }

    // beat = place in the bar in quarter notes (0-4)
    void draw(const Game& g, float beat, float dt)
    {
        lights(g, beat, dt);
        // parts that move
        for (int f = 0; f < kNumFlips; ++f) { static const int steps[5] = { 7, 7, 5, 5, 7 }; const Flip& q = kFlips[f]; part(f, (int)std::lround((g.angle[f] - q.down) / (q.up - q.down) * (float)steps[f])); }
        int fallen = 0; for (int i = 0; i < 4; ++i) fallen |= !g.targetUp[i] << i; part(5, fallen);      // one picture for every combination
        for (int i = 0; i < VW * VH; ++i) { const uint8_t* p = &base_[(size_t)i * 3]; px[i] = (uint32_t)(p[0] << 16 | p[1] << 8 | p[2]); }
        for (int l = L_KICK; l < kLights; ++l) if (low_[l].d) glow(low_[l], copy_[l].data(), lamp[l]);
        record(); inserts(g, beat); plunger(g);
        if (sweepAll_ > 0.02f) mirrorBall(sweepAll_);
        std::memcpy(under_, px, sizeof under_);
        for (const Ball& b : g.ball) if (b.where == Where::Table) sphere(b.x, b.y, ground(b.x, b.y), false);
        for (const Ball& b : g.ball) if (b.where == Where::Ramp && b.ramp >= 2 && b.ramp < 4) sphere(b.x, b.y, 0, false);
        for (const Ball& b : g.ball) if (b.where == Where::Ramp && b.ramp == 4) sphere(b.x, b.y, 2, false);
        above(px);
        for (int l = L_KICK; l < kLights; ++l) if (high_[l].d) glow(high_[l], high_[l].d, lamp[l]);
        for (const Ball& b : g.ball) if (b.where == Where::Hole && b.tunnel) below(1 - b.hold / kUnder);
        for (const Ball& b : g.ball) if (b.where == Where::Ramp && b.ramp < 2) sphere(b.x, b.y, g.height(b.ramp, b.along) + 1, true);
        for (const Ball& b : g.ball) if (b.where == Where::Record) { float x, y, h; g.onRecord(b, x, y, h); sphere(x, y, h + 1, true); }
        sparks();
    }

    static void place(float x, float y, float h, float& u, float& v, float& z)
    {
        static const float k = 1 / kTiltFar - 1, dz = 2200 * k, dy = std::sqrt((float)VH * VH - dz * dz), A = ((float)VH / kTiltFar - dy) / k, a = -dy / VH, b = dz / VH;
        const float q = VH - y; z = 2200 + q * b + h * a; u = VW / 2.0f + (x - VW / 2.0f) * 2200 / z; v = VH - A + 2200 * (A + q * a - h * b) / z;
    }
    static float ground(float x, float y)       // the deck is higher, a slope leads up to it
    {
        if (x > 340 && x < 616 && y > 58 && y < 262) { bool in = false; for (int i = 0, j = kDeckN - 1; i < kDeckN; j = i++) if ((kDeck[i][1] > y) != (kDeck[j][1] > y) && x < (kDeck[j][0] - kDeck[i][0]) * (y - kDeck[i][1]) / (kDeck[j][1] - kDeck[i][1]) + kDeck[i][0]) in = !in; if (in) return kDeckH; if (y > 250 && x > 420 && x < 520) return kDeckH * (262 - y) / 12; }
        if (x > 392 && x < 548 && y > 38 && y <= 62) return kDeckH * (y - 38) / 24; return 0;
    }

private:
    struct Piece { int owner = 0, frame = 0, group = 0, x = 0, y = 0, w = 0, h = 0; const uint8_t* d = nullptr; bool lit = false; int across = 0; std::vector<uint8_t> on; };
    static void mask(Piece& p) { if (!p.d) return; p.across = (p.w + 15) / 16; p.on.assign((size_t)(p.across * ((p.h + 15) / 16)), 0); for (int y = 0; y < p.h; ++y) for (int x = 0; x < p.w; ++x) { const uint8_t* s = p.d + (y * p.w + x) * 3; if (s[0] | s[1] | s[2]) p.on[(size_t)(y / 16 * p.across + x / 16)] = 1; } }
    struct Spark { float x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, left = 0; uint32_t c = 0; } spark_[160];
    Piece table_, upper_, low_[kLights], high_[kLights]; std::vector<Piece> patch_; std::vector<uint8_t> base_, copy_[kLights]; std::vector<uint16_t> depth_;
    const uint8_t *label_ = nullptr, *letters_ = nullptr; int shown_[6] = {}, from_[VH] = {}, to_[VH] = {}, next_ = 0; uint32_t under_[VW * VH] = {}, dice_ = 77;
    float flash_[kLights] = {}, time_ = 0, turn_ = 0, sweep_ = 0, sweepAll_ = 0, popupLeft_ = 0;
    static Piece light(Piece p) { p.lit = true; return p; }
    float rnd() { dice_ = dice_ * 1664525u + 1013904223u; return (float)(dice_ >> 8) / 16777216.0f; }
    void tell(int n, float x, float y) { popup = n; float z; place(x, y, 30, popupX, popupY, z); popupLeft_ = 0.9f; }
    void burst(float x, float y, float z, uint32_t c, int n, float wild = 1) { if (!effects) return; while (n--) { Spark& s = spark_[next_++ % 160]; const float a = 6.2832f * rnd(), v = (60 + 190 * rnd()) * wild; s.x = x; s.y = y; s.z = z; s.vx = v * std::cos(a); s.vy = v * std::sin(a); s.vz = (60 + 170 * rnd()) * wild; s.left = (0.35f + 0.4f * rnd()) * (0.4f + 0.6f * wild); s.c = c; } }
    static uint32_t plus(uint32_t a, uint32_t b) { const uint32_t s = (a & 0xFEFEFE) + (b & 0xFEFEFE), o = s & 0x1010100; return (s | (o - (o >> 8))) & 0xFFFFFF; }
    static uint32_t times(uint32_t c, int k) { return ((c & 0xFF00FF) * (uint32_t)k >> 8 & 0xFF00FF) | ((c & 0xFF00) * (uint32_t)k >> 8 & 0xFF00); }

    void put(const Piece& p)
    {
        for (int y = 0; y < p.h; ++y) { const uint8_t* s = p.d + y * p.w * 5; size_t o = (size_t)((p.y + y) * VW + p.x); for (int x = 0; x < p.w; ++x, s += 5, ++o) { base_[o * 3] = s[0]; base_[o * 3 + 1] = s[1]; base_[o * 3 + 2] = s[2]; depth_[o] = (uint16_t)(s[3] | s[4] << 8); } }
    }
    void part(int owner, int frame)
    {
        if (shown_[owner] == frame) return; shown_[owner] = frame; const int want = frame; int x = 0, y = 0, w = 0, h = 0;
        for (const Piece& p : patch_)
        {
            if (p.owner != owner) continue; if (frame == 0) { if (!w) { x = p.x; y = p.y; w = p.w; h = p.h; } continue; }
            if (p.frame != want) continue; if (!p.lit) { put(p); continue; } const Piece& l = low_[p.group]; if (!l.d) continue;
            for (int j = std::max(p.y, l.y); j < std::min(p.y + p.h, l.y + l.h); ++j) { const int a = std::max(p.x, l.x), b = std::min(p.x + p.w, l.x + l.w); if (b > a) std::memcpy(&copy_[p.group][(size_t)((j - l.y) * l.w + a - l.x) * 3], p.d + ((j - p.y) * p.w + a - p.x) * 3, (size_t)(b - a) * 3); }
        }
        if (frame || !w) return;                // back to how it was
        for (int j = y; j < y + h; ++j) for (int i = x; i < x + w; ++i) { const size_t o = (size_t)(j * VW + i); const uint8_t* s = table_.d + o * 5; base_[o * 3] = s[0]; base_[o * 3 + 1] = s[1]; base_[o * 3 + 2] = s[2]; depth_[o] = (uint16_t)(s[3] | s[4] << 8); }
        for (int k = L_KICK; k < kLights; ++k) { const Piece& l = low_[k]; if (!l.d) continue; const int a = std::max(x, l.x), b = std::min(x + w, l.x + l.w); for (int j = std::max(y, l.y); j < std::min(y + h, l.y + l.h) && b > a; ++j) { const size_t o = (size_t)((j - l.y) * l.w + a - l.x) * 3; std::memcpy(&copy_[k][o], l.d + o, (size_t)(b - a) * 3); } }
    }

    void lights(const Game& g, float beat, float dt)
    {
        const float pulse = std::exp(-3.5f * (beat - std::floor(beat))); const int q = (int)beat; const bool play = g.state == State::Play, party = play && (g.multi || g.party > 0); const int want = play ? g.wanted() : 0;
        turn_ += dt * 3.4f; if (sweep_ > 0) sweep_ -= dt; sweepAll_ += ((party ? 1.0f : sweep_ > 0 ? 0.8f : 0.0f) - sweepAll_) * std::fmin(1.0f, dt * 4);
        const float idle = 0.5f + 0.5f * std::sin(time_ * 1.3f), blink = 0.35f + 0.65f * pulse; float w[kLights] = {};
        for (int i = L_KICK; i <= L_CONGA; ++i) w[i] = want & kShotBumper ? 0.15f + 0.5f * (q % 3 == i - L_KICK ? pulse : 0) : 0.10f;
        w[L_TUNNEL] = want & kShotTunnel ? blink : 0.30f; w[L_LOCK] = want & kShotLock ? blink : 0.25f; w[L_LEFT] = want & (kShotRamp | kShotTunnel) ? blink : 0.38f; w[L_RIGHT] = want & kShotRamp ? 0.35f + 0.65f * (1 - pulse) : 0.38f; w[L_TUBE] = 0.18f + 0.15f * pulse; w[L_BELL] = 0.30f + 0.25f * pulse;
        if (!play) { for (int i = L_KICK; i < L_PARTY0; ++i) w[i] = 0.5f + 0.5f * std::sin(time_ * 2.6f - (float)i * 0.9f); w[L_PARTY0] = 0.30f * idle; w[L_PARTY1] = 0.30f * (1 - idle); }
        if (party) { w[L_PARTY0] = q & 1 ? 0.15f : 0.35f + 0.5f * pulse; w[L_PARTY1] = q & 1 ? 0.35f + 0.5f * pulse : 0.15f; for (int i = L_KICK; i <= L_CONGA; ++i) w[i] = std::fmax(w[i], (i + q) & 1 ? pulse * (i < L_TOM ? 0.8f : 0.3f) : 0.1f); }
        if (g.tilt) for (float& x : w) x = 0;
        for (int i = L_KICK; i < kLights; ++i) lamp[i] = effects ? std::fmin(1.35f, std::fmax(w[i], g.tilt ? 0 : flash_[i])) : (i < L_PARTY0 && i != L_SLING0 && i != L_SLING1 ? 0.35f : 0);
    }
    void glow(const Piece& p, const uint8_t* s, float bright)
    {
        const uint32_t k = (uint32_t)(bright * 256); if (k < 6) return;
        for (int y = 0; y < p.h; ++y) { uint32_t* o = px + (p.y + y) * VW + p.x; const uint8_t* on = &p.on[(size_t)(y / 16 * p.across)]; for (int x = 0; x < p.w; ++x, s += 3) { if (!(x & 15) && !on[x >> 4]) { const int n = std::min(16, p.w - x) - 1; x += n; s += n * 3; continue; } const uint32_t c = (uint32_t)(s[0] << 16 | s[1] << 8 | s[2]); if (!c) continue; if (k <= 256) o[x] = plus(o[x], times(c, (int)k)); else { const uint32_t a = std::min(255u, s[0] * k >> 8), b = std::min(255u, s[1] * k >> 8), d = std::min(255u, s[2] * k >> 8); o[x] = plus(o[x], a << 16 | b << 8 | d); } } }
    }
    void record()
    {
        float u, v, z; place(kRecordX, kRecordY, 17, u, v, z); const float s = 2200 / z, r = 57.0f * s, c = std::cos(turn_), q = std::sin(turn_);
        for (int y = (int)(v - r); y <= (int)(v + r); ++y) for (int x = (int)(u - r); x <= (int)(u + r); ++x) { if (y < 0 || x < 0) continue; const float a = ((float)x - u) / r, b = ((float)y - v) / r, d = a * a + b * b; if (d > 1 || d < 0.006f) continue; const uint8_t* t = label_ + ((int)(63.5f + 60 * (b * c - a * q)) * 128 + (int)(63.5f + 60 * (a * c + b * q))) * 3; uint32_t& p = px[y * VW + x]; p = (uint32_t)std::min(255, (int)((p >> 16) * t[0]) / 215) << 16 | (uint32_t)std::min(255, (int)((p >> 8 & 255) * t[1]) / 215) << 8 | (uint32_t)std::min(255, (int)((p & 255) * t[2]) / 215); }
        for (int k = 0; k < 2; ++k) { const float a = turn_ + 3.1416f * (float)k; for (int i = 0; i < 5200; ++i) { const float rr = (64 + 104.0f * (float)(i / 52) / 100) * s, t = a + ((float)(i % 52) - 26) * 0.011f; const int x = (int)(u + rr * std::cos(t)), y = (int)(v + rr * std::sin(t)); if (x > 44 && y > 1 && x < VW && y < VH) px[y * VW + x] = plus(px[y * VW + x], times(0x302A34, (int)(256 - 9.5f * std::fabs((float)(i % 52) - 26)) / 2)); } }
    }
    void letter(int n, float x, float y, float h, bool on, uint32_t c)
    {
        float u, v, z; place(x, y, h, u, v, z); const int s = 20; const int ox = (int)(u + 0.5f) - s / 2, oy = (int)(v + 0.5f) - s / 2;
        for (int j = 0; j < s; ++j) for (int i = 0; i < s; ++i) { const int k = letters_[(n * s + j) * s + i]; if (oy + j < 0) continue; uint32_t& p = px[(oy + j) * VW + ox + i]; const float d = std::hypot((float)i - 9.5f, (float)j - 9.5f); if (on && d < 8.3f) p = plus(times(p, 60), times(c, 210)); if (k) p = plus(times(p, 256 - k), times(on ? 0xFFFFFFu : 0x8A6A5Au, k)); }
        if (on) halo(u, v, 24, c, 90);
    }
    void halo(float u, float v, float r, uint32_t c, int k)
    {
        const int x0 = std::max(0, (int)(u - r)), x1 = std::min(VW - 1, (int)(u + r)), y0 = std::max(0, (int)(v - r)), y1 = std::min(VH - 1, (int)(v + r));
        for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) { const float a = ((float)x - u) / r, b = ((float)y - v) / r, d = 1 - a * a - b * b; if (d > 0) px[y * VW + x] = plus(px[y * VW + x], times(c, (int)((float)k * d * d))); }
    }
    void inserts(const Game& g, float beat)
    {
        const float pulse = std::exp(-3.0f * (beat - std::floor(beat))); static const uint32_t c[3] = { 0xE8302A, 0xF08A20, 0x20B8C0 };
        for (int i = 0; i < 3; ++i) letter(i, kLaneX[i], kLaneY + 14, kDeckH, g.lane[i], c[i]);
        for (int s = 0; s < 2; ++s) letter(3, s ? 2 * kMid - 257 : 257, 456, 0, g.magnet[s] && g.state == State::Play, 0xE8302A);
        for (int i = 0; i < 4; ++i) if (g.vibe[i] || g.vibeHit[i] > 0) { float u, v, z; place(kVibeAt[i][0], kVibeAt[i][1] + 21, 0, u, v, z); halo(u, v, 21, 0xFFC060, 180); if (g.vibeHit[i] > 0) { place(kVibeAt[i][0], kVibeAt[i][1], 10, u, v, z); halo(u, v, 30, 0xFFE0B0, 220); } }
        for (int i = 0; i < 4; ++i) if (!g.targetUp[i]) { float u, v, z; place(84.5f + 23.0f * (float)i, 387.0f, 0, u, v, z); halo(u, v, 20, 0xFFC060, 170); }
        // arrows to the shots that the track wants, running towards the goal
        static const struct { float x, y, turn; int shot; } arrow[] = { { 296, 334, 3.14f, kShotTunnel }, { 377, 334, -2.10f, kShotRamp | kShotTunnel }, { 556, 336, -0.95f, kShotRamp }, { 684, 262, -1.57f, kShotOrbit }, { kMid, 318, -1.57f, kShotLock } };
        const int want = g.state == State::Play ? g.wanted() : 0;
        for (const auto& a : arrow) for (int k = 0; k < 3; ++k)
        {
            const bool on = want & a.shot; const float o = -13.0f * (float)k, cx = a.x + o * std::cos(a.turn), cy = a.y + o * std::sin(a.turn); float u, v, z; place(cx, cy, 0, u, v, z); const float bright = on ? 0.25f + 0.75f * std::fmax(0.0f, std::cos((beat * 2 + (float)k * 0.33f) * 6.2832f)) : 0;
            for (int y = (int)v - 9; y <= (int)v + 9; ++y) for (int x = (int)u - 9; x <= (int)u + 9; ++x) { const float dx = (float)x - u, dy = (float)y - v, f = dx * std::cos(a.turn) + dy * std::sin(a.turn), w = std::fabs(-dx * std::sin(a.turn) + dy * std::cos(a.turn)), e = f + w; if (e > 5 || e < 0 || w > 7.5f) continue; uint32_t& p = px[y * VW + x]; p = on ? plus(times(p, 90), times(0xFFD050, (int)(230 * bright))) : times(p, 150); }
            if (on) halo(u, v, 18, 0xFFB030, (int)(110 * bright));
        }
        if (g.save > 0 && g.state == State::Play) { float u, v, z; place(kMid, 510, 0, u, v, z); halo(u, v, 17, 0xFFB040, 160 + (int)(90 * pulse)); }
    }
    void plunger(const Game& g)
    {
        const float down = g.pulling ? g.pull * 22 : 0; for (int i = 0; i < 9; ++i) { float u, v, z; place(kPlungerX, 486 + down + (float)i * (36 - down) / 9, 8, u, v, z); for (int x = -7; x <= 7; ++x) for (int y = 0; y < 2; ++y) { const int o = ((int)v + y) * VW + (int)u + x; if (o >= 0 && o < VW * VH) px[o] = y ? 0x504A58 : 0xD8D4E0; } }
        float u, v, z; place(kPlungerX, 483 + down, 8, u, v, z); for (int y = -3; y <= 3; ++y) for (int x = -9; x <= 9; ++x) { const int o = ((int)v + y) * VW + (int)u + x; if (o >= 0 && o < VW * VH) px[o] = y < -1 ? 0xFF7060 : 0xC02820; }
    }
    void mirrorBall(float k)
    {
// wide soft patches of coloured light, much bigger than a ball and never white, so that nobody takes them for one
        static const uint32_t c[5] = { 0xFF3090, 0x2090FF, 0xFFA020, 0x9040FF, 0x20D8B0 };
        for (int i = 0; i < 11; ++i)
        {
            const float a = time_ * 0.40f + (float)i * 1.72f, r = 70 + 33.0f * (float)i, x = 374 + r * std::cos(a) * 1.15f, y = 260 + r * std::sin(a) * 0.72f; float u, v, z; place(x, y, 0, u, v, z);
            const float R = 46 + 5.0f * (float)(i % 4), Q = R * 0.72f; const int k2 = (int)(74 * k), x0 = std::max(0, (int)(u - R)), x1 = std::min(VW - 1, (int)(u + R)), y0 = std::max(0, (int)(v - Q)), y1 = std::min(VH - 1, (int)(v + Q));
            for (int yy = y0; yy <= y1; ++yy) for (int xx = x0; xx <= x1; ++xx) { const float p = ((float)xx - u) / R, q = ((float)yy - v) / Q, d = 1 - p * p - q * q; if (d > 0) { uint32_t& o = px[yy * VW + xx]; o = plus(o, times(c[i % 5], (int)((float)k2 * std::fmin(1.0f, d * 1.25f)))); } }
        }
    }
    void above(uint32_t* o) { for (int y = 0; y < VH; ++y) { const uint8_t* s = upper_.d + (y * VW + from_[y]) * 6; for (int x = from_[y]; x < to_[y]; ++x, s += 6) if (s[3]) { uint32_t& p = o[y * VW + x]; p = plus(times(p, 256 - s[3]), (uint32_t)(s[0] << 16 | s[1] << 8 | s[2])); } } }

    // A chrome ball: mirrors the table around it and the lamps of the room
    void sphere(float x, float y, float h, bool high)
    {
        float u, v, z, su, sv, sz; place(x, y, h + kR, u, v, z); const float r = kR * 1.06f * 2200 / z; const bool lift = high && h > 6;
        place(x + 4, y - 0.5f, h, su, sv, sz); const float sr = r * 1.14f;      // on the ground it stands on: table, deck, or the floor of a solid ramp (wires have none)
        for (int j = (int)(sv - sr); j <= (int)(sv + sr); ++j) for (int i = (int)(su - sr); i <= (int)(su + sr); ++i)
        {
            if (i < 0 || j < 0 || i >= VW || j >= VH) continue; const float a = ((float)i - su) / sr, b = ((float)j - sv) / (sr * 0.88f), d = 1 - a * a - b * b; if (d <= 0) continue;
            const int o = j * VW + i; const uint8_t* q = upper_.d + o * 6; float dark = 190 * std::fmin(1.0f, d * 1.5f);
            if (lift) { if (q[3] < 200) continue; dark *= 0.75f; } else dark *= std::fmin(1.0f, std::fmax(0.0f, (18 - std::fabs((float)depth_[(size_t)o] / 100 + 2050 - sz)) / 8));
            px[o] = times(px[o], (int)(256 - dark));
        }
        for (int j = (int)(v - r); j <= (int)(v + r) + 1; ++j) for (int i = (int)(u - r); i <= (int)(u + r) + 1; ++i)
        {
            if (i < 0 || j < 0 || i >= VW || j >= VH) continue; const float a = ((float)i - u) / r, b = ((float)j - v) / r, d = a * a + b * b; if (d > 1.12f) continue; const float n = std::sqrt(std::fmax(0.0f, 1 - d)); const int o = j * VW + i, at = (int)((z - n * r * 0.9f - 2050) * 100);
            if (!high && depth_[(size_t)o] < at - 250) continue; const uint8_t* q = upper_.d + o * 6; if (high && q[3] > 200 && (q[4] | q[5] << 8) < at - 150) continue;
            // the direction of the mirrored look: near the rim it goes out over the table, in the middle back up to the eye
            const float far = 14 + 120 * d * d; const int mi = std::min(VW - 1, std::max(0, (int)(u + a * far))), mj = std::min(VH - 1, std::max(0, (int)(v + b * far * 0.9f))); uint32_t c = times(under_[mj * VW + mi], (int)(90 + 130 * d)); const float t = std::fmax(0.0f, 1 - d * 1.1f); c = plus(c, times(0xD4DAE8, (int)(170 * t * (0.75f - 0.45f * b)) + 62));
            const float s1 = (a + 0.38f) * (a + 0.38f) + (b + 0.42f) * (b + 0.42f), s2 = (a - 0.45f) * (a - 0.45f) + (b + 0.25f) * (b + 0.25f); if (s1 < 0.07f) c = plus(c, times(0xFFF4E4, (int)(256 * (1 - s1 / 0.07f)))); if (s2 < 0.03f) c = plus(c, times(0x80B0FF, (int)(200 * (1 - s2 / 0.03f))));
            const float edge = std::fmin(1.0f, (1.12f - d) * 5); px[o] = edge >= 1 ? c : plus(times(px[o], (int)(256 * (1 - edge))), times(c, (int)(256 * edge)));
        }
    }
    void below(float t)                         // a light runs along below the edge of the record, where the ball is now
    {
        for (int k = 0; k < 5; ++k) { const float q = t - 0.05f * (float)k; if (q < 0 || q > 1) continue; const float a = 0.93f + (2.02f - 0.93f) * q; float u, v, z; place(kRecordX + (kRecordR - 3) * std::cos(a), kRecordY + (kRecordR - 3) * std::sin(a), 10, u, v, z); halo(u, v, 24.0f - 3 * (float)k, 0x30E0F0, 210 - 38 * k); }
    }
    void sparks() { for (const Spark& s : spark_) if (s.left > 0) { float u, v, z; place(s.x, s.y, s.z, u, v, z); const int k = (int)(std::fmin(1.0f, s.left * 4) * 256); for (int j = 0; j < 2; ++j) for (int i = 0; i < 2; ++i) { const int x = (int)u + i, y = (int)v + j; if (x >= 0 && y >= 0 && x < VW && y < VH) px[y * VW + x] = plus(px[y * VW + x], times(s.c, k)); } halo(u, v, 6, s.c, k / 2); } }
};

} // namespace pinball
