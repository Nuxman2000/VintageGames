// duel_view.h (made by prep_duo.py from break_view.h) - draws Break Beat Box Duo live: a window into space, glass blocks that burst, light, sparks and waves. Draft.
// The picture is the inside of the frame, 1000 x 490. The game itself knows nothing of this: the view sees from the cells what has broken.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "duel_new.h"
#include "caps_duo.h"

namespace duel {

constexpr int VW = 1000, VH = 490, VO = 15;                // VO: the frame at the left and top
static const uint32_t kColour[13] = { 0, 0xFF3E4E, 0xFF8A24, 0xFFD628, 0x46D654, 0x1EC8E6, 0x3E76FF, 0xA854FF, 0xFF5CBE, 0xBAC8DC, 0x96A0B4, 0xFFC428, 0x2C2438 };
static const uint32_t kPlayer[2] = { 0xFF4438, 0x3C8CFF };

static inline uint32_t mixc(uint32_t a, uint32_t b, int f) { return (((a & 0xFF00FF) * (uint32_t)(256 - f) + (b & 0xFF00FF) * (uint32_t)f) >> 8 & 0xFF00FF) | (((a & 0xFF00) * (uint32_t)(256 - f) + (b & 0xFF00) * (uint32_t)f) >> 8 & 0xFF00); }
static inline uint32_t addc(uint32_t a, uint32_t b)       // light on light, stops at white
{
    uint32_t rb = (a & 0xFF00FF) + (b & 0xFF00FF), g = (a & 0xFF00) + (b & 0xFF00);
    if (rb & 0x1000000) rb |= 0xFF0000;
    if (rb & 0x100) rb = (rb & ~0x100u) | 0xFF;
    if (g & 0x10000) g = 0xFF00;
    return (rb & 0xFF00FF) | (g & 0xFF00);
}
static inline uint32_t dim(uint32_t c, int f) { return ((c & 0xFF00FF) * (uint32_t)f >> 8 & 0xFF00FF) | ((c & 0xFF00) * (uint32_t)f >> 8 & 0xFF00); }

class View
{
public:
    uint32_t px[VW * VH];
    bool effects = true;
    int  hits = 0;                                        // blocks since the ball last touched the paddle

    View()
    {
        for (int y = 0; y < VH; ++y) for (int x = 0; x < VW; ++x)          // clouds of gas, once; the colours come with the level
        {
            const float u = x / 150.0f, v = y / 150.0f, w = fbm(u + 7, v + 3, 3), n = fbm(u + w * 1.7f, v + w * 1.1f, 5), k = 1.7f * (n - 0.34f);
            cloud_[y * VW + x] = (uint8_t)(255 * clamp(k, 0, 1));
        }
        for (Star& s : star_) { s.x = rnd() * VW; s.y = rnd() * VH; s.z = 0.2f + rnd() * rnd() * 0.8f; }
        for (int i = 0; i < 128 * 128; ++i) { const float x = (i % 128 - 63.5f) / 63.5f, y = (i / 128 - 63.5f) / 63.5f, d = std::sqrt(x * x + y * y); glow_[i] = d < 1 ? (uint8_t)(255 * (1 - d) * (1 - d)) : 0; }
        for (int c = 1; c < 13; ++c) paintBlock(c);
    }

    void fresh() { level_ = 0; hits = 0; for (Shard& s : shard_) s.left = 0; for (Popup& p : popup_) p.left = 0; show_ = 0; }      // another game or level was put in

    // after every tick() of the game; events: what it reported
    void follow(const Game& g, int events, float dt)
    {
        time_ += dt;
        if (g.wallNo + 1 != level_ || g.breakable > had_) { newLevel(g); }
        had_ = g.breakable;
        for (int p = 0; p < 2; ++p) if (events & (p ? kPaddleRight : kPaddleLeft)) { hits = 0; kick_[p] = 1; const Ball* b = nearest(g, p); if (b && effects) { const float y = b->y - VO; sparks(b->x, y, 26, mixc(kPlayer[p], 0xFFFFFF, 130), 430, p ? -1 : 1); ring(kFace[p], y, 62, mixc(kPlayer[p], 0xFFFFFF, 90), 0.32f); flash(kFace[p], y, 95, kPlayer[p], 0.24f); } }
        way_ = g.last == 0 ? -1.0f : 1.0f;                // splinters fall to the one who hit the block
        int broken = 0; float bx = 0, by = 0;
        for (int i = 0; i < kCells; ++i)
        {
            const uint8_t was = cell_[i], now = g.cell[i]; if (was == now) continue; cell_[i] = now;
            const float x = kCellX + (i % kCols + 0.5f) * kCellW, y = (i / kCols + 0.5f) * kCellH;
            if (now != kEmpty) { wave(x, y, 5); sparks(x, y, 12, 0xE0F0FF, 300, 0); continue; }
            ++broken; ++hits; bx += x; by += y; const uint32_t c = kColour[was];
            if (was == kBomb) { ring(x, y, 190, 0xFF9030, 0.5f); ring(x, y, 120, 0xFFE080, 0.35f); flash(x, y, 150, 0xFFB050, 0.35f); wave(x, y, 16); sparks(x, y, 40, 0xFFC050, 700, 0); shake_ = 1; }
            else { wave(x, y, 6); flash(x, y, 70, c, 0.22f); sparks(x, y, 7, mixc(c, 0xFFFFFF, 120), 380, 0); }
            shards(x, y, c, was == kBomb ? 12 : 9);
        }
        if (broken) { if (hits >= 3) { popup(bx / broken, by / broken, hits); ring(bx / broken, by / broken, 34 + 5.0f * (hits > 14 ? 14 : hits), rainbow(hits), 0.35f); } }
        else if (events & kHard) { const Ball* b = nearest(g, 2); if (b) sparks(b->x, b->y - VO, 10, 0xFFE070, 340, 0); }
        if (events & kMissed)
        {
            const int p = g.server; const float x = p ? kFace[1] + 13 : kFace[0] - 13, y = g.padCentre(p) - VO; hits = 0; lost_[p] = 1; way_ = p ? 1.0f : -1.0f;
            for (int i = 0; i < 26; ++i) shard(x, y + (rnd() - 0.5f) * 110, i % 3 ? 0xCDD8EC : kPlayer[p], 420, 3 + rnd() * 5);
            ring(x, y, 200, kPlayer[p], 0.6f); popup(p ? 60.0f : 830.0f, VH / 2, -(2 - p));
        }
        if (events & kCaught) for (int p = 0; p < 2; ++p) if (g.big[p] > was_[p][0] || g.laser[p] > was_[p][1] || (g.score[p] >= had5_[p] + 5 && !(events & (kMissed | kBoom)))) { const float x = kFace[p], y = g.padCentre(p) - VO; ring(x, y, 90, 0xFFFFFF, 0.4f); sparks(x, y, 24, 0xFFF0A0, 420, 0); }
        for (int p = 0; p < 2; ++p) { was_[p][0] = g.big[p]; was_[p][1] = g.laser[p]; had5_[p] = g.score[p]; }
        if (events & kWon) show_ = 2.2f;
        if (show_ > 0) { const float before = show_; show_ -= dt; if ((int)(before * 9) != (int)(show_ * 9)) { const float x = 90 + rnd() * 760, y = 60 + rnd() * 370; const uint32_t c = rnd() < 0.6f ? kPlayer[g.winner()] : kColour[1 + (int)(rnd() * 7.99f)]; sparks(x, y, 46, c, 460, 0); flash(x, y, 130, c, 0.3f); ring(x, y, 110, c, 0.5f); } }

        for (int i = 0; i < kBalls; ++i)                  // where the balls have been
        {
            const Ball& b = g.ball[i]; Trail& t = trail_[i];
            if (!b.on || g.state != State::Play) { t.n = 0; continue; }
            if (t.n == 0 || std::hypot(b.x - t.x[0], b.y - t.y[0]) > 7) { for (int k = kTrail - 1; k > 0; --k) { t.x[k] = t.x[k - 1]; t.y[k] = t.y[k - 1]; } t.x[0] = b.x; t.y[0] = b.y; t.n = t.n < kTrail ? t.n + 1 : kTrail; }
        }
        for (Shard& s : shard_) if (s.left > 0) { s.left -= dt; s.vx += 620 * s.way * dt; s.x += s.vx * dt; s.y += s.vy * dt; s.a += s.va * dt; if (s.y < 3 || s.y > VH - 3) s.vy = -s.vy * 0.6f; }
        for (Spark& s : spark_) if (s.left > 0) { s.left -= dt; const float k = 1 - 2.2f * dt; s.vx *= k; s.vy *= k; s.x += s.vx * dt; s.y += s.vy * dt; }
        for (Ring& r : ring_) if (r.left > 0) r.left -= dt;
        for (Ring& r : flash_) if (r.left > 0) r.left -= dt;
        for (Wave& w : wave_) if (w.on) { w.age += dt; if (w.age > 0.9f) w.on = false; }
        for (Popup& p : popup_) if (p.left > 0) { p.left -= dt; p.y -= 14 * dt; }
        for (int p = 0; p < 2; ++p) { kick_[p] -= kick_[p] * clamp(dt * 8, 0, 1); lost_[p] -= lost_[p] * clamp(dt * 4, 0, 1); } shake_ -= shake_ * clamp(dt * 9, 0, 1); intro_ += dt;
    }

    void draw(const Game& g)
    {
        const uint8_t* n = cloud_; for (uint32_t& p : px) p = air_[*n++];
        for (const Star& s : star_)
        {
            float x = s.x + (effects ? (float)time_ * s.z * 9 : 0); x = std::fmod(x, (float)VW); const int ix = (int)x, iy = (int)s.y; const int f = (int)(60 + 195 * s.z * (0.75f + 0.25f * std::sin((float)time_ * (2 + 3 * s.z) + s.y)));
            add(ix, iy, dim(0xDCE8FF, f)); if (s.z > 0.6f) { add(ix + 1, iy, dim(0xDCE8FF, f / 3)); add(ix - 1, iy, dim(0xDCE8FF, f / 3)); add(ix, iy + 1, dim(0xDCE8FF, f / 3)); add(ix, iy - 1, dim(0xDCE8FF, f / 3)); }
        }
        const float jolt = effects ? shake_ * std::sin((float)time_ * 80) * 6 : 0;
        for (int i = 0; i < kCells; ++i) if (cell_[i]) block(g, i, jolt);
        for (int p = 0; p < 2; ++p)
        {
            const auto at = [&](int d) { return p ? VW - 1 - d : d; };
            if (lost_[p] > 0.02f) for (int y = 0; y < VH; ++y) for (int d = 0; d < 150; ++d) add(at(d), y, dim(kPlayer[p], (int)(lost_[p] * 200 * (150 - d) / 150)));
            for (int y = 0; y < VH; ++y) for (int d = 0; d < 9; ++d) add(at(d), y, dim(kPlayer[p], 20 * (9 - d)));
        }
        if (effects) for (const Ring& r : flash_) if (r.left > 0) glow(r.x, r.y, r.size, r.colour, (int)(330 * r.left / r.all));
        for (int i = 0; i < kNumExtras; ++i) if (g.cap[i].on) capsule(i, g.cap[i].x, g.cap[i].y - VO);
        if (effects) for (const Shard& s : shard_) if (s.left > 0) piece(s);
        for (int p = 0; p < 2; ++p) paddle(g, p);
        for (const Shot& s : g.shot) for (int k = 0; k < 2; ++k) if (s.on[k]) { const float back = s.who ? 1.0f : -1.0f, x = s.x, y = s.y[k] - VO; if (effects) { glow(x + 14 * back, y, 46, kPlayer[s.who], 230); for (int i = 0; i < 4; ++i) glow(x + (26 + i * 16) * back, y, 22 - i * 4, kPlayer[s.who], 150 - i * 30); } bar(s.who ? x : x - 32, y - 2.5f, 32, 5, 0xFFF0C0); bar(s.who ? x : x - 32, y - 1, 32, 2, 0xFFFFFF); }
        for (int i = 0; i < kBalls; ++i) if (g.ball[i].on) ball(g, i);
        if (effects)
        {
            for (const Spark& s : spark_) if (s.left > 0) { const int f = (int)(256 * clamp(s.left / s.all * 1.6f, 0, 1)); const float len = 0.022f; for (int k = 0; k < 6; ++k) { const int x = (int)(s.x - s.vx * len * k / 6), y = (int)(s.y - s.vy * len * k / 6), q = f * (6 - k) / 6; add(x, y, dim(s.colour, q)); add(x + 1, y, dim(s.colour, q)); add(x, y + 1, dim(s.colour, q)); add(x + 1, y + 1, dim(s.colour, q)); } }
            for (const Ring& r : ring_) if (r.left > 0) circle(r);
            for (const Popup& p : popup_) if (p.left > 0) { char t[16]; if (p.n < 0) std::snprintf(t, sizeof t, "+%d", kMissPoints); else std::snprintf(t, sizeof t, "%d HITS", p.n); const int size = p.n < 0 ? 9 : p.n >= 10 ? 5 : p.n >= 6 ? 4 : 3; write(p.x, p.y - 30, t, size, p.n < 0 ? kPlayer[-p.n - 1] : rainbow(p.n), (int)(256 * clamp(p.left * 3, 0, 1))); }
        }
    }

private:
    static constexpr int kTrail = 16;
    struct Star  { float x, y, z; } star_[130];
    struct Shard { float x, y, vx, vy, a, va, size, left, all; uint32_t colour; float way; } shard_[240] = {};
    struct Spark { float x, y, vx, vy, left, all; uint32_t colour; } spark_[400] = {};
    struct Ring  { float x, y, size, left, all; uint32_t colour; } ring_[16] = {}, flash_[24] = {};
    struct Wave  { bool on; float x, y, high, age; } wave_[16] = {};
    struct Popup { float x, y, left; int n; } popup_[4] = {};
    struct Trail { float x[kTrail], y[kTrail]; int n; } trail_[kBalls] = {};
    uint8_t  cloud_[VW * VH], glow_[128 * 128], edge_[38 * 49];
    uint32_t air_[256] = {}, block_[13][38 * 49];
    uint8_t  cell_[kCells] = {};
    int      had5_[2] = {}, level_ = 0, had_ = 0, nShard_ = 0, nSpark_ = 0, nRing_ = 0, nFlash_ = 0, nWave_ = 0, nPop_ = 0;
    float    kick_[2] = {}, lost_[2] = {}, was_[2][2] = {}, way_ = 1, shake_ = 0, show_ = 0, intro_ = 0; double time_ = 0; uint32_t seed_ = 99;

    float rnd() { seed_ = seed_ * 1664525u + 1013904223u; return (float)(seed_ >> 8) / 16777216.0f; }
    static float clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
    static float dice(int x, int y) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return (float)((h ^ h >> 16) & 0xFFFF) / 65536.0f; }
    static float noise(float x, float y) { const int i = (int)std::floor(x), j = (int)std::floor(y); float u = x - i, v = y - j; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v); return (dice(i, j) * (1 - u) + dice(i + 1, j) * u) * (1 - v) + (dice(i, j + 1) * (1 - u) + dice(i + 1, j + 1) * u) * v; }
    static float fbm(float x, float y, int o) { float r = 0, a = 0.5f; while (o--) { r += a * noise(x, y); x = x * 2 + 5.2f; y = y * 2 + 1.3f; a *= 0.5f; } return r; }
    static uint32_t rainbow(int n) { return kColour[1 + (n + 1) % 8]; }
    const Ball* nearest(const Game& g, int p) const { const Ball* n = nullptr; const auto far_ = [p](const Ball& b) { return p == 0 ? b.x : p == 1 ? -b.x : std::fabs(b.x - 500); }; for (const Ball& b : g.ball) if (b.on && (!n || far_(b) < far_(*n))) n = &b; return n; }

    void add(int x, int y, uint32_t c) { if ((unsigned)x < (unsigned)VW && (unsigned)y < (unsigned)VH) { uint32_t& p = px[y * VW + x]; p = addc(p, c); } }
    void bar(float x, float y, int w, int h, uint32_t c) { for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) { const int a = (int)x + i, b = (int)y + j; if ((unsigned)a < (unsigned)VW && (unsigned)b < (unsigned)VH) px[b * VW + a] = c; } }
    void glow(float x, float y, float r, uint32_t c, int f)
    {
        if (f <= 0 || r < 2) return;
        int a = (int)(x - r), b = (int)(x + r) + 1, t = (int)(y - r), u = (int)(y + r) + 1; if (a < 0) a = 0; if (t < 0) t = 0; if (b > VW) b = VW; if (u > VH) u = VH;
        const int step = (int)(63.5f / r * 65536), x0 = (int)((a - x + r) * 63.5f / r * 65536);
        for (int j = t; j < u; ++j) { int v = (int)((j - y + r) * 63.5f / r); if (v < 0 || v > 127) continue; const uint8_t* row = glow_ + v * 128; int q = x0; for (int i = a; i < b; ++i, q += step) { const int k = q >> 16; if ((unsigned)k > 127) continue; int l = row[k] * f >> 8; if (l > 256) l = 256; if (l > 1) { uint32_t& p = px[j * VW + i]; p = addc(p, dim(c, l)); } } }
    }
    void circle(const Ring& r)
    {
        const float k = 1 - r.left / r.all, R = r.size * (1 - (1 - k) * (1 - k)), wide = 2 + 7 * (1 - k); const int f = (int)(230 * (1 - k)), t = (int)(r.y - R - wide), u = (int)(r.y + R + wide);
        for (int y = t < 0 ? 0 : t; y <= u && y < VH; ++y)
        {
            const float dy = y - r.y, o = (R + wide) * (R + wide) - dy * dy, in = (R - wide) * (R - wide) - dy * dy; if (o <= 0) continue; const float xo = std::sqrt(o), xi = in > 0 && R > wide ? std::sqrt(in) : 0;
            for (int s = -1; s <= 1; s += 2) for (float x = xi; x <= xo; x += 1) { const float d = std::fabs(std::sqrt(x * x + dy * dy) - R) / wide; if (d < 1) add((int)(r.x + s * x), y, dim(r.colour, (int)(f * (1 - d)))); }
        }
    }

    void ring(float x, float y, float size, uint32_t c, float sec) { ring_[nRing_++ & 15] = { x, y, size, sec, sec, c }; }
    void flash(float x, float y, float size, uint32_t c, float sec) { flash_[nFlash_++ % 24] = { x, y, size, sec, sec, c }; }
    void wave(float x, float y, float high) { wave_[nWave_++ & 15] = { true, x, y, high, 0 }; }
    void popup(float x, float y, int n) { popup_[nPop_++ & 3] = { clamp(n < 0 ? x : x - 60, 10, 850), clamp(y, 50, VH - 40), 0.8f, n }; for (int i = 0; i < 4; ++i) if (&popup_[i] != &popup_[(nPop_ - 1) & 3]) popup_[i].left = 0; }
    void sparks(float x, float y, int n, uint32_t c, float fast, int side) { for (int i = 0; i < n; ++i) { const float a = side ? (side < 0 ? 1.7f : -1.45f) + 2.9f * rnd() : 6.2831853f * rnd(), v = fast * (0.25f + 0.75f * rnd()), l = 0.25f + 0.45f * rnd(); spark_[nSpark_++ % 400] = { x, y, std::cos(a) * v, std::sin(a) * v, l, l, c }; } }
    void shard(float x, float y, uint32_t c, float fast, float size) { const float a = 6.2831853f * rnd(), v = fast * (0.3f + 0.7f * rnd()), l = 0.5f + 0.6f * rnd(); shard_[nShard_++ % 240] = { x, y, std::cos(a) * v - 60 * way_, std::sin(a) * v, a, (rnd() - 0.5f) * 22, size, l, l, c, way_ }; }
    void shards(float x, float y, uint32_t c, int n) { for (int i = 0; i < n; ++i) shard(x + (rnd() - 0.5f) * 30, y + (rnd() - 0.5f) * 40, mixc(c, rnd() < 0.5f ? 0xFFFFFF : 0x101020, (int)(110 * rnd())), 260, 4 + rnd() * 6); }
    void piece(const Shard& s)                            // a turning splinter: it shines when it faces the light
    {
        const float c = std::cos(s.a), n = std::sin(s.a), h = s.size, w = s.size * 0.6f; const int f = (int)(256 * clamp(s.left / s.all * 2.5f, 0, 1)), R = (int)(h + 2); const uint32_t col = mixc(s.colour, 0xFFFFFF, (int)(150 * clamp(c * 1.6f - 0.6f, 0, 1)));
        for (int j = -R; j <= R; ++j) for (int i = -R; i <= R; ++i) { const float u = i * c + j * n, v = -i * n + j * c; if (std::fabs(u) > h || std::fabs(v) > w * (1 - 0.5f * (u + h) / (2 * h))) continue; const int x = (int)s.x + i, y = (int)s.y + j; if ((unsigned)x < (unsigned)VW && (unsigned)y < (unsigned)VH) px[y * VW + x] = mixc(px[y * VW + x], v < -w * 0.3f ? mixc(col, 0xFFFFFF, 90) : col, f); }
    }

    void newLevel(const Game& g)
    {
        static const uint32_t kAir[8][3] = { { 0x060A22, 0x24308C, 0x8C5CE0 }, { 0x07101E, 0x0C5470, 0x40C8B8 }, { 0x14061E, 0x701C64, 0xF06890 }, { 0x0C0C14, 0x5C2A18, 0xF09040 }, { 0x041410, 0x105C40, 0x80D868 }, { 0x100618, 0x44208C, 0x4890F0 }, { 0x160810, 0x801C30, 0xF08858 }, { 0x080C18, 0x344058, 0xA8B8D8 } };
        level_ = g.wallNo + 1; intro_ = 0; std::memcpy(cell_, g.cell, kCells); const uint32_t* a = kAir[(level_ - 1) & 7];
        for (int i = 0; i < 256; ++i) air_[i] = i < 150 ? mixc(a[0], a[1], i * 200 / 150) : mixc(mixc(a[0], a[1], 200), a[2], (i - 150) * 170 / 105);
    }

    void paintBlock(int c)
    {
        const uint32_t base = kColour[c]; const bool metal = c >= 9 && c <= 11;
        for (int y = 0; y < 49; ++y) for (int x = 0; x < 38; ++x)
        {
            const float X = std::fabs(x + 0.5f - 19) - 11.5f, Y = std::fabs(y + 0.5f - 24.5f) - 17, qx = X > 0 ? X : 0, qy = Y > 0 ? Y : 0, in = 6 - std::sqrt(qx * qx + qy * qy) - 0.0f + (X < 0 && Y < 0 ? -(X > Y ? X : Y) : 0);
            edge_[y * 38 + x] = (uint8_t)(255 * clamp(in, 0, 1));
            const float u = (x + 0.5f) / 38, v = (y + 0.5f) / 49; uint32_t p = mixc(mixc(base, 0xFFFFFF, 40), mixc(base, 0x08041C, 110), (int)(256 * v));
            if (metal) { const float s = std::sin((u * 0.8f + v) * 11); p = mixc(p, s > 0 ? 0xFFFFFF : 0x202030, (int)(70 * std::fabs(s))); }
            if (in < 4) p = u + v < 0.98f ? mixc(p, 0xFFFFFF, 130) : mixc(p, 0x080418, 120);      // the slanted rim
            else if (in < 5) p = mixc(p, 0x080418, 70);
            else if (!metal && v < 0.46f) p = mixc(p, 0xFFFFFF, (int)(95 * (1 - v)));             // glass: the upper half mirrors the light
            if (c == 10) { const float l = std::fabs(u - 0.5f - 0.16f * std::sin(v * 9) - 0.05f * std::sin(v * 31)); if (l < 0.045f) p = 0x282C40; else if (l < 0.085f) p = mixc(p, 0xFFFFFF, 90); if (std::fabs(v - 0.42f - 0.35f * (u - 0.5f)) < 0.025f && u > 0.45f) p = 0x282C40; }
            if (c == 11 && std::fabs(u - 0.5f) + std::fabs(v - 0.5f) * 1.1f < 0.24f) p = mixc(0xFFF4B0, 0xC07808, (int)(256 * v));
            if (c == 12) { const float d = std::hypot((u - 0.5f) * 38, (v - 0.5f) * 49); if (d < 12) p = d < 5 ? 0xFFF0B0 : d < 9.5f ? 0xFF6A18 : 0x100818; else if (((int)(x + y) / 6) & 1 && in > 5 && (v < 0.2f || v > 0.8f)) p = 0xE0A018; }
            block_[c][y * 38 + x] = p;
        }
    }
    void block(const Game& g, int i, float jolt)
    {
        const int c = cell_[i], col = i % kCols, row = i / kCols; float x = kCellX + col * kCellW, y = row * kCellH + jolt, shine = 0;
        if (effects)
        {
            const float mx = x + 19, my = y + 24;
            for (const Wave& w : wave_) if (w.on) { const float dx = mx - w.x, dy = my - w.y, d = std::sqrt(dx * dx + dy * dy) + 1, k = (w.age * 620 - d) / 70; if (k > 0 && k < 1) { const float s = std::sin(k * 3.1416f) * w.high * std::exp(-d / 210); x += dx / d * s; y += dy / d * s; shine += s * 0.055f; } }
            const float late = intro_ - 0.045f * ((4.5f - std::fabs(row - 4.5f)) * 1.6f + std::fabs(col - 2.0f) * 0.7f); if (late < 0) return; if (late < 0.28f) { const float k = 1 - late / 0.28f; y += (row < 5 ? -150 : 150) * k * k; shine += k * 0.7f; }      // a new level flies in
            const float sweep = std::fmod((float)time_ * 420, 2600.0f) - (mx + my); if (sweep > 0 && sweep < 60) shine += 0.22f;      // now and then light runs across
            if (c == kBomb) shine += 0.12f + 0.12f * std::sin((float)time_ * 7);
        }
        const int f = (int)(256 * clamp(shine, 0, 0.9f)), x0 = (int)std::floor(x + 0.5f), y0 = (int)std::floor(y + 0.5f); const uint32_t* s = block_[c];
        for (int j = 0; j < 49; ++j) { const int yy = y0 + j; if ((unsigned)yy >= (unsigned)VH) continue; for (int k = 0; k < 38; ++k) { const int xx = x0 + k, a = edge_[j * 38 + k]; if (!a || (unsigned)xx >= (unsigned)VW) continue; uint32_t p = s[j * 38 + k]; if (f) p = mixc(p, 0xFFFFFF, f); uint32_t& o = px[yy * VW + xx]; o = a == 255 ? p : mixc(o, p, a); } }
        if (effects && c == kBomb) glow(x + 19, y + 24, 34, 0xFF6010, (int)(120 + 90 * std::sin((float)time_ * 7)));
        (void)g;
    }

    void capsule(int k, float x, float y)
    {
        if (effects) glow(x, y, 62, kCapGlow[k], (int)(130 + 40 * std::sin((float)time_ * 8)));
        const int x0 = (int)(x - 34), y0 = (int)(y - 17 + (effects ? 2 * std::sin((float)time_ * 6) : 0));
        for (int j = 0; j < 34; ++j) for (int i = 0; i < 68; ++i) { const uint32_t c = kCap[k][j * 68 + i]; const int a = (int)(c >> 24), xx = x0 + i, yy = y0 + j; if (a && (unsigned)xx < (unsigned)VW && (unsigned)yy < (unsigned)VH) { uint32_t& o = px[yy * VW + xx]; o = mixc(o, c & 0xFFFFFF, a + (a >> 7)); } }
    }
    void paddle(const Game& g, int p)                     // player 1 (red) looks to the right, player 2 (blue) to the left
    {
        const float h = g.padHeight(p), top = g.padCentre(p) - VO - h / 2, kick = kick_[p], push = effects ? kick * 10 : 0, x = p ? kFace[1] + push : kFace[0] - kPadW - push; const bool gun = g.laser[p] > 0; const uint32_t light = gun ? 0xFFC040 : p ? 0x5AC8FF : 0xFF9070;
        if (effects) glow(x + (p ? 6 : 20), top + h / 2, h * 0.75f, light, (int)(70 + 190 * kick));
        for (int j = 0; j < (int)h; ++j) for (int i = 0; i < 26; ++i)
        {
            const float ex = std::fabs(i + 0.5f - 13), ey = (float)j < h / 2 ? j + 0.5f : h - j - 0.5f; if (ey < 12 && std::hypot(ex, 12 - ey) > 12.6f) continue;
            const float u = (i + 0.5f) / 26; uint32_t c = ey < 24 ? kPlayer[p] : 0xCDD8EC; const float s = 1 - std::fabs(u - 0.28f) * 4; c = mixc(c, u < 0.5f ? 0xFFFFFF : 0x0A0A20, (int)(u < 0.5f ? 130 * (s > 0 ? s : 0) : 230 * (u - 0.5f)));
            if (ey > 24 && ey < 26.5f) c = 0x202438;
            const int f = (int)(60 + 190 * kick); if (ey > 34 && ex < 5.5f) c = mixc(light, 0xFFFFFF, f > 256 ? 256 : f); else if (ey > 32 && ex < 7.5f) c = 0x202438;
            if (effects) c = mixc(c, 0xFFFFFF, (int)(150 * kick));      // the whole paddle lights up
            const int xx = (int)x + i, yy = (int)top + j; if ((unsigned)xx < (unsigned)VW && (unsigned)yy < (unsigned)VH) px[yy * VW + xx] = c;
        }
        if (gun) for (float y : { top + kGun, top + h - kGun }) { const float a = p ? x - 13 : x + 23, m = p ? x - 17 : x + 37; bar(a, y - 5, 16, 10, 0x505870); bar(a, y - 5, 16, 3, 0xC0C8E0); bar(m, y - 2, 6, 5, 0xFF7040); if (effects) glow(m + 3, y, 20, 0xFF5020, 200); }
    }
    void ball(const Game& g, int i)                       // it shines in the colour of the one who hit it last
    {
        const Ball& b = g.ball[i]; const float x = b.x, y = b.y - VO; const uint32_t c = kPlayer[b.last]; const Trail& t = trail_[i];
        if (effects)
        {
            glow(x, y, 105, c, 90);                       // the ball lights up what is around it
            for (int k = t.n - 1; k > 0; --k) { const float q = 1 - (float)k / kTrail; glow(t.x[k], t.y[k] - VO, 8 + 15 * q, c, (int)(150 * q)); }
            glow(x, y, 30, c, 256);
        }
        for (int j = -12; j <= 12; ++j) for (int k = -12; k <= 12; ++k) { const float d = std::sqrt((float)(j * j + k * k)); if (d > 11.5f) continue; const float l = clamp(1 - std::hypot(k + 4.0f, j + 4.0f) / 15, 0, 1); const int xx = (int)x + k, yy = (int)y + j; if ((unsigned)xx >= (unsigned)VW || (unsigned)yy >= (unsigned)VH) continue; uint32_t& p = px[yy * VW + xx]; p = mixc(p, mixc(mixc(c, 0xB8C8E8, 170), 0xFFFFFF, (int)(256 * l)), (int)(256 * clamp(11.5f - d, 0, 1))); }
    }
    void write(float x, float y, const char* t, int s, uint32_t c, int f)
    {
        static const struct { char c; uint8_t r[7]; } kFont[] = { { '0', { 14, 17, 19, 21, 25, 17, 14 } }, { '1', { 4, 12, 4, 4, 4, 4, 14 } }, { '2', { 14, 17, 1, 6, 8, 16, 31 } }, { '3', { 30, 1, 1, 14, 1, 1, 30 } }, { '4', { 2, 6, 10, 18, 31, 2, 2 } }, { '5', { 31, 16, 30, 1, 1, 17, 14 } }, { '6', { 6, 8, 16, 30, 17, 17, 14 } }, { '7', { 31, 1, 2, 4, 8, 8, 8 } }, { '8', { 14, 17, 17, 14, 17, 17, 14 } }, { '9', { 14, 17, 17, 15, 1, 2, 12 } }, { '+', { 0, 4, 4, 31, 4, 4, 0 } }, { 'H', { 17, 17, 17, 31, 17, 17, 17 } }, { 'I', { 14, 4, 4, 4, 4, 4, 14 } }, { 'T', { 31, 4, 4, 4, 4, 4, 4 } }, { 'S', { 15, 16, 16, 14, 1, 1, 30 } } };
        for (int pass = 0; pass < 2; ++pass)
        {
            float at = x; for (const char* q = t; *q; ++q, at += 6 * s) for (const auto& l : kFont) if (l.c == *q)
                for (int j = 0; j < 7; ++j) for (int i = 0; i < 5; ++i) if (l.r[j] >> (4 - i) & 1) for (int b = 0; b < s; ++b) for (int a = 0; a < s; ++a) { const int xx = (int)at + i * s + a + (pass ? 0 : 2), yy = (int)y + j * s + b + (pass ? 0 : 2); if ((unsigned)xx < (unsigned)VW && (unsigned)yy < (unsigned)VH) { uint32_t& p = px[yy * VW + xx]; p = mixc(p, pass ? mixc(0xFFFFFF, c, j * 36) : 0x08041C, f); } }
        }
    }
};

} // namespace duel
