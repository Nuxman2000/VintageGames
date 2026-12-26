// belt_view.h - draws Beat Belt live, 1000 x 524: a factory whose machines are the band. Draft.
//
// The hall is a finished picture for day, evening and night (factory2.cpp), slowly blended with the levels. It is a quiet place: only the
// belts, the pads and the sled move all the time. In the background a small press makes a block now and then and throws it to the left onto a
// belt, and every ten to twenty seconds a robot arm carries a block from one box to the other. The game knows nothing of all this.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include "belt_play.h"
#include "pics_index.h"

namespace belt {

constexpr int VW = 1000, VH = 524;
static const uint32_t kPadColour[7] = { 0, 0xF03A28, 0x3088F0, 0xA85CF0, 0xFFC428, 0xF4EEDC, 0xFFFFFF };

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
    float sledX = 3.0f;                                   // 0-6, glides to its place
    int   best = 0;                                       // best score until now
    int   timeOfDay = -1;                                 // -1 = goes with the levels, 0 day, 1 evening, 2 night

    explicit View(const uint32_t* pictures) : pic_(pictures) { std::memcpy(bg_, pic_ + kPlace[P_HALL0].at, sizeof bg_); }

    void fresh() { for (Bit& b : bits_) b.kind = 0; for (Loose& l : loose_) l.on = false; for (auto& s : yo_) for (float& y : s) y = 0; for (float& x : xo_) x = 0; burst_ = 0; was_ = Game(); comboUp_ = 0; lean_ = leanV_ = 0; }

    // Once for every step of the game
    void follow(const Shown& p, int e, float dt)
    {

        const Game& g = p.g;
        const float goal = (float)g.sled, d = goal - sledX, most = 65.0f * dt * std::fmax(0.3f, std::fabs(d) / 5), step = std::fabs(d) < 0.02f ? d : clamp(d, -most, most); sledX += step;
        const float v = dt > 0 ? step / dt : 0; leanV_ += (-(v - vWas_) * 0.65f - lean_ * 260 * dt - leanV_ * 9 * dt); lean_ += leanV_ * dt; vWas_ = v; lean_ = clamp(lean_, -1.6f, 1.6f);
        
        if (e & kStarted) door_ = 1;
        if (e & kCaught) { const int s = g.lane + kStacks - 1 - g.sled; if (s >= 0 && s < kStacks) { squash_[s] = 1; const float x = sx(s), y = topY(g, s); for (int i = 0; i < 3; ++i) dust(x + rnd(30), y + 14, rnd(60), -10 * random()); } }
        if (e & kMissed) { for (Loose& l : loose_) if (!l.on) { l = { true, 0, was_.colour ? was_.colour : 5, 500 + (was_.lane - 1.5f) * 75, 454, rnd(90), 420, 0, rnd(7) }; break; } flashRed_ = 1; }
        if (e & kSet) { burst_ = kFlashTime; nBurst_ = 0; for (int s = 0; s < kStacks; ++s) for (int y = 0; y < g.height[s]; ++y) if (g.dead[s][y] && nBurst_ < kStacks * kMost) boom_[nBurst_++] = { s, y, g.pile[s][y] }; chain_ = g.chain; }
        if (burst_ > 0 && (burst_ -= dt) <= 0)
        {
            for (int i = 0; i < nBurst_; ++i) { const Cell& c = boom_[i]; const float x = sx(c.s), y = 454 - 15.0f * c.y + 14; const uint32_t col = kPadColour[c.c]; for (int k = 0; k < 5; ++k) shard(x + rnd(30), y + rnd(8), rnd(170), -60 - 190 * random(), col); }
            for (int s = 0; s < kStacks; ++s) { int to = 0; float y[kMost + 1] = {}; for (int k = 0; k < was_.height[s] && k <= kMost; ++k) if (!was_.dead[s][k]) { y[to] = yo_[s][k] - 15.0f * (k - to); ++to; } for (int k = 0; k <= kMost; ++k) yo_[s][k] = y[k], yv_[s][k] = 0; }
        }
        was_ = g;
    }

    // One picture; dt = time since the last one
    void draw(const Shown& p, float dt)
    {
        time_ += dt; daylight(p, dt); std::memcpy(px, bg_, sizeof px);
        belts(p, dt); back_ = true; press(dt); arm(dt); back_ = false; sign(p, dt); tapes(p, dt); pads(p, dt); particles(dt); plates(p); numbers(p, dt);
        flashRed_ = std::fmax(0.0f, flashRed_ - 3 * dt); if (flashRed_ > 0) for (int i = 0; i < 4; ++i) glow(i & 1 ? 1000 : 0, i & 2 ? 524 : 0, 420, 260, 0xC02010, 0.30f * flashRed_);
    }

private:
    struct Bit { int kind = 0; float x = 0, y = 0, vx = 0, vy = 0, left = 0, all = 1, size = 0, a = 0, va = 0; uint32_t c = 0; } bits_[520];      // 1 spark, 2 splinter, 3 steam, 4 ring, 5 dust
    struct Loose { bool on = false; int hits = 0, c = 1; float x = 0, y = 0, vx = 0, vy = 0, a = 0, va = 0; } loose_[4];
    struct Cell { int s, y, c; } boom_[kStacks * kMost];
    const uint32_t* pic_; uint32_t bg_[VW * VH]; Game was_;
    float time_ = 0, day_ = 0, mixed_ = -1, belt_ = 0, door_ = 0, flashRed_ = 0, burst_ = 0, lean_ = 0, leanV_ = 0, vWas_ = 0, hop_ = 0, nextIn_ = 0;
    float yo_[kStacks][kMost + 1] = {}, yv_[kStacks][kMost + 1] = {}, xo_[kStacks] = {}, squash_[kStacks] = {}, gust_[kLanes] = {}, lit_[kLanes] = {}, aim_[kStacks] = {}; uint32_t laneC_[kLanes] = {}, aimC_ = 0, boost_ = 0;
    int   nBurst_ = 0, row_ = VH, mixA_ = 0, mixB_ = 0, mixF_ = 0, next_ = 0, at_ = 0, chain_ = 0, tint_[3] = { 256, 256, 256 };
    uint32_t seed_ = 77;
    // the background: the press (place in its round, blocks on the side belt), the arm (seconds until it moves, place in its round)
    bool back_ = false; float round_ = 0, down_ = 0, rest_ = 6, move_ = -1, tipX_ = 784, tipY_ = 268, comboUp_ = 0; int made_ = 1, held_ = 2, right_ = VW;
    struct Block { bool on = false; int c = 0; float x = 0, fly = 0; } block_[4];

    static float clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
    static float smooth(float a, float b, float x) { const float t = clamp((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
    float random() { seed_ = seed_ * 1664525u + 1013904223u; return (float)(seed_ >> 8) / 16777216.0f; }
    float rnd(float w) { return w * (2 * random() - 1); }
    float sx(int s) const { return middle() + ((float)s - 0.5f * (kStacks - 1)) * 75; }
    float middle() const { return 500 + (sledX - 0.5f * (kPlaces - 1)) * 75; }
    float topY(const Game& g, int s) const { return 454 - 15.0f * (float)(g.height[s] - 1); }
    uint32_t light(uint32_t c) const { if (back_) c = mixc(c, 0x6C6C66, 70); return addc(boost_, ((c >> 16 & 255) * (uint32_t)tint_[0] >> 8) << 16 | ((c >> 8 & 255) * (uint32_t)tint_[1] >> 8) << 8 | ((c & 255) * (uint32_t)tint_[2] >> 8)); }

    // --- brushes
    void put(int n, float fx, float fy, int alpha = 256, int top = 0, int low = VH, bool plain = false, int leftmost = 0, int rightmost = VW)
    {
        const Place& s = kPlace[n]; const int x0 = (int)std::lround(fx), y0 = (int)std::lround(fy); const uint32_t* q = pic_ + s.at;
        for (int y = std::max(top, y0); y < std::min(low, y0 + s.h); ++y) { const uint32_t* a = q + (y - y0) * s.w - x0; uint32_t* o = px + y * VW; for (int x = std::max(leftmost, x0); x < std::min(rightmost, x0 + s.w); ++x) { const uint32_t c = a[x]; const int f = (int)(c >> 24) * alpha >> 8; if (f) o[x] = mixc(o[x], plain ? c : light(c), f + (f >> 7)); } }
    }
    // The point (ax, ay) of the picture lies at (x, y); turned and enlarged, smooth
    void spin(int n, float x, float y, float ax, float ay, float turn, float size, float flat = 1, int low = VH)
    {
        const Place& s = kPlace[n]; const uint32_t* q = pic_ + s.at; const float co = std::cos(turn), si = std::sin(turn); float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
        for (int i = 0; i < 4; ++i) { const float u = ((i & 1 ? s.w : 0) - ax) * size, v = ((i & 2 ? s.h : 0) - ay) * size * flat, a = x + u * co - v * si, b = y + u * si + v * co; x0 = std::fmin(x0, a); x1 = std::fmax(x1, a); y0 = std::fmin(y0, b); y1 = std::fmax(y1, b); }
        const int X0 = std::max(0, (int)x0), X1 = std::min(right_ - 1, (int)x1 + 1), Y0 = std::max(0, (int)y0), Y1 = std::min(low - 1, (int)y1 + 1); const float k = 1 / size, kv = k / flat;
        for (int Y = Y0; Y <= Y1; ++Y) for (int X = X0; X <= X1; ++X)
        {
            const float dx = (float)X + 0.5f - x, dy = (float)Y + 0.5f - y, u = (dx * co + dy * si) * k + ax - 0.5f, v = (dy * co - dx * si) * kv + ay - 0.5f; const int iu = (int)std::floor(u), iv = (int)std::floor(v); if (iu < -1 || iv < -1 || iu >= s.w || iv >= s.h) continue;
            const int fu = (int)((u - (float)iu) * 256), fv = (int)((v - (float)iv) * 256); uint32_t a = 0, r = 0, g = 0, b = 0;
            for (int i = 0; i < 4; ++i) { const int cx = iu + (i & 1), cy = iv + (i >> 1); if (cx < 0 || cy < 0 || cx >= s.w || cy >= s.h) continue; const uint32_t c = q[cy * s.w + cx], w = (uint32_t)((i & 1 ? fu : 256 - fu) * (i & 2 ? fv : 256 - fv) >> 8) * (c >> 24); a += w; r += (c >> 16 & 255) * w; g += (c >> 8 & 255) * w; b += (c & 255) * w; }
            if (a < 256) continue; const uint32_t c = (r / a) << 16 | (g / a) << 8 | b / a; const int f = (int)(a >> 8); uint32_t& o = px[Y * VW + X]; o = mixc(o, light(c), f + (f >> 7));
        }
    }
    template <class F> void round(float x, float y, float rx, float ry, F f)      // f(pixel, 0-256) inside an ellipse, 256 in the middle
    {
        const int X0 = std::max(0, (int)(x - rx)), X1 = std::min(VW - 1, (int)(x + rx)), Y0 = std::max(0, (int)(y - ry)), Y1 = std::min(VH - 1, (int)(y + ry)); const float ix = 1 / rx, iy = 1 / ry;
        for (int Y = Y0; Y <= Y1; ++Y) { const float dy = ((float)Y - y) * iy, r = 1 - dy * dy; for (int X = X0; X <= X1; ++X) { const float dx = ((float)X - x) * ix, d = r - dx * dx; if (d > 0) f(px[Y * VW + X], (int)(256 * d * d)); } }
    }
    void glow(float x, float y, float rx, float ry, uint32_t c, float much) { const int m = (int)(256 * clamp(much, 0, 1)); if (m > 2) round(x, y, rx, ry, [=](uint32_t& p, int f) { p = addc(p, dim(c, f * m >> 8)); }); }
    void shade(float x, float y, float rx, float ry, float much) { const int m = (int)(256 * much); round(x, y, rx, ry, [=](uint32_t& p, int f) { p = dim(p, 256 - (std::min(256, f * 2) * m >> 8)); }); }
    void block(int x0, int y0, int x1, int y1, uint32_t c) { for (int y = std::max(0, y0); y < std::min(VH, y1); ++y) for (int x = std::max(0, x0); x < std::min(VW, x1); ++x) px[y * VW + x] = c; }
    void stroke(float x0, float y0, float x1, float y1, uint32_t c, float much, int wide = 1)
    {
        const float dx = x1 - x0, dy = y1 - y0; const int n = (int)std::fmax(std::fabs(dx), std::fabs(dy)) + 1, m = (int)(256 * clamp(much, 0, 1));
        for (int i = 0; i <= n; ++i) { const int x = (int)(x0 + dx * (float)i / (float)n), y = (int)(y0 + dy * (float)i / (float)n); for (int k = 0; k < wide; ++k) for (int j = 0; j < wide; ++j) { const int X = x + k, Y = y + j; if (X >= 0 && Y >= 0 && X < VW && Y < VH) px[Y * VW + X] = addc(px[Y * VW + X], dim(c, m)); } }
    }
    void line(float x0, float y0, float x1, float y1, uint32_t c, int wide) { const float dx = x1 - x0, dy = y1 - y0; const int n = (int)std::fmax(std::fabs(dx), std::fabs(dy)) + 1; for (int i = 0; i <= n; ++i) { const int x = (int)(x0 + dx * (float)i / (float)n), y = (int)(y0 + dy * (float)i / (float)n); block(x, y, x + wide, y + wide, c); } }

    // --- small things that fly
    Bit& bit() { at_ = (at_ + 1) % 520; return bits_[at_]; }
    void spark(float x, float y, float vx, float vy, uint32_t c, float s) { Bit& b = bit(); b = Bit(); b.kind = 1; b.x = x; b.y = y; b.vx = vx; b.vy = vy; b.c = c; b.left = b.all = s * (0.6f + 0.6f * random()); }
    void shard(float x, float y, float vx, float vy, uint32_t c) { Bit& b = bit(); b = Bit(); b.kind = 2; b.x = x; b.y = y; b.vx = vx; b.vy = vy; b.c = mixc(c, random() < 0.5f ? 0xFFFFFF : 0x201818, (int)(90 * random())); b.left = b.all = 0.9f + 0.5f * random(); b.size = 3 + 4 * random(); b.a = 6 * random(); b.va = rnd(14); }
    void steam(float x, float y, float vx, float vy, float size, float s, float thick, uint32_t c = 0xE8E8EC) { Bit& b = bit(); b = Bit(); b.kind = 3; b.x = x; b.y = y; b.vx = vx; b.vy = vy; b.size = size; b.a = thick; b.c = c; b.left = b.all = s * (0.8f + 0.4f * random()); }
    void ring(float x, float y, uint32_t c) { Bit& b = bit(); b = Bit(); b.kind = 4; b.x = x; b.y = y; b.c = c; b.left = b.all = 0.4f; }
    void dust(float x, float y, float vx, float vy) { steam(x, y, vx, vy, 5, 0.3f, 0.28f, 0xC8B8A0); }
    void particles(float dt)
    {
        for (Bit& b : bits_)
        {
            if (!b.kind) continue; if ((b.left -= dt) <= 0) { b.kind = 0; continue; } const float k = b.left / b.all;
            if (b.kind == 1) { b.vy += 700 * dt; const float ox = b.x, oy = b.y; b.x += b.vx * dt; b.y += b.vy * dt; stroke(ox, oy, b.x, b.y, b.c, 0.35f + 0.65f * k, 2); }
            else if (b.kind == 2)
            {
                b.vy += 1000 * dt; b.x += b.vx * dt; b.y += b.vy * dt; b.a += b.va * dt; if (b.y > 512 && b.vy > 0) { b.y = 512; b.vy *= -0.4f; b.vx *= 0.6f; b.va *= 0.5f; }
                const float co = std::cos(b.a) * b.size, si = std::sin(b.a) * b.size; const int r = (int)b.size + 1, f = (int)(256 * std::fmin(1.0f, k * 3)); const uint32_t c = light(b.c); for (int y = -r; y <= r; ++y) for (int x = -r; x <= r; ++x) { const float u = (float)x * co + (float)y * si, v = (float)y * co - (float)x * si, m = b.size * b.size; const int X = (int)b.x + x, Y = (int)b.y + y; if (std::fabs(u) < m && std::fabs(v) < m * 0.6f && X >= 0 && Y >= 0 && X < VW && Y < VH) px[Y * VW + X] = mixc(px[Y * VW + X], v < -m * 0.2f ? addc(c, 0x303030) : c, f); }
            }
            else if (b.kind == 3) { b.vx *= 1 - 1.5f * dt; b.x += b.vx * dt; b.y += b.vy * dt; const float r = b.size * (2.6f - 1.6f * k); const int m = (int)(256 * b.a * std::fmin(1.0f, k * 1.6f)); const uint32_t c = light(b.c); round(b.x, b.y, r, r, [=](uint32_t& p, int f) { p = mixc(p, c, f * m >> 8); }); }
            else { const float r = 12 + 60 * (1 - k); const int n = 40; for (int i = 0; i < n; ++i) { const float a = 6.2832f * (float)i / n, a2 = 6.2832f * (float)(i + 1) / n; stroke(b.x + r * std::cos(a), b.y + 0.55f * r * std::sin(a), b.x + r * std::cos(a2), b.y + 0.55f * r * std::sin(a2), b.c, 0.7f * k, 2); } }
        }
    }

    // --- day, evening, night: three levels each, the picture is blended a few rows at a time
    void daylight(const Shown& p, float dt)
    {
        float want = timeOfDay >= 0 ? (float)timeOfDay : 0;
        if (timeOfDay < 0) { const float at = std::fmod(((float)(p.g.pads) / 10.0f) / 3.0f, 3.0f), whole = std::floor(at); want = whole + smooth(0.6f, 1.0f, at - whole); }
        float d = want - day_; if (d > 1.5f) d -= 3; if (d < -1.5f) d += 3; day_ += clamp(d, -0.5f * dt, 0.5f * dt); if (day_ < 0) day_ += 3; if (day_ >= 3) day_ -= 3;
        const float seen = std::floor(day_ * 64) / 64; if (seen != mixed_ && row_ >= VH) { mixed_ = seen; mixA_ = (int)seen % 3; mixB_ = (mixA_ + 1) % 3; mixF_ = (int)((seen - (float)(int)seen) * 256); row_ = 0; }
        for (int n = 0; n < 88 && row_ < VH; ++n, ++row_) { const uint32_t *a = pic_ + kPlace[P_HALL0 + mixA_].at + row_ * VW, *b = pic_ + kPlace[P_HALL0 + mixB_].at + row_ * VW; uint32_t* o = bg_ + row_ * VW; if (!mixF_) for (int x = 0; x < VW; ++x) o[x] = a[x] & 0xFFFFFF; else for (int x = 0; x < VW; ++x) o[x] = mixc(a[x], b[x], mixF_); }
        static const float kTint[3][3] = { { 1, 1, 1 }, { 1.0f, 0.82f, 0.68f }, { 0.70f, 0.66f, 0.72f } }; const int a = (int)day_ % 3, b = (a + 1) % 3; const float f = day_ - std::floor(day_); for (int i = 0; i < 3; ++i) tint_[i] = (int)(256 * (kTint[a][i] * (1 - f) + kTint[b][i] * f));
    }
    float night() const { return day_ <= 2 ? smooth(0.6f, 1.8f, day_) : 1 - (day_ - 2); }
    // --- the hall
    void belts(const Shown& p, float dt)
    {
        static const float kSpeed = 13; belt_ += p.running ? dt * kSpeed / p.g.travel() * 0.8f : 0; belt_ -= std::floor(belt_ / 1.3f) * 1.3f;
        for (int y = 152; y < 318; ++y)
        {
            const float z = 3969 / ((float)y + 8.8f), k = 900 / z, much = clamp((k - 34) / 30, 0.15f, 1); float u = (z + belt_) / 1.3f; u -= std::floor(u); float v = (z + belt_) / 0.26f; v -= std::floor(v); const float fine = clamp((k - 58) / 14, 0, 1);
            int f = 256; if (u < 0.12f) f = 256 + (int)(48 * much); else if (u < 0.24f) f = 256 - (int)(90 * much); if (v < 0.2f) f = (int)((float)f * (1 - 0.28f * fine)); if (f == 256) continue;
            for (int l = 0; l < kLanes; ++l) { const float m = 500 + ((float)l - 1.5f) * k; uint32_t* o = px + y * VW; for (int x = (int)(m - 0.44f * k); x < (int)(m + 0.44f * k); ++x) if (f < 256) o[x] = dim(o[x], f); else o[x] = addc(o[x], dim(o[x], f - 256) + 0x040404); }
        }
        for (int l = 0; l < kLanes; ++l) if (lit_[l] > 0.02f) for (int y = 152; y < 318; ++y)
        {
            const float k = 900 * ((float)y + 8.8f) / 3969, m = 500 + ((float)l - 1.5f) * k; const uint32_t c = dim(laneC_[l], (int)(lit_[l] * (22 + 36 * (float)(y - 152) / 166))); uint32_t* o = px + y * VW; for (int x = (int)(m - 0.44f * k); x < (int)(m + 0.44f * k); ++x) o[x] = addc(o[x], c);
        }
        door_ = std::fmax(0.0f, door_ - 1.5f * dt); glow(500, 142, 96, 26, 0xFF7820, 0.22f + 0.22f * smooth(0, 1, door_));
    }
    // A round of nine seconds: a blank slides in, the head comes down slowly, the block is thrown to the left onto the side belt
    void press(float dt)
    {
        const float was = round_; round_ += dt; auto now = [&](float t) { return was < t && round_ >= t; }; const float y = 321;
        down_ = smooth(2.4f, 3.5f, round_) - smooth(3.8f, 5.3f, round_);
        if (now(3.5f)) { made_ = (made_ + 1 + (int)(2.99f * random())) % 4; for (float s : { -1.0f, 1.0f }) steam(252 + s * 30, 328, s * 26, -8, 6, 1.1f, 0.22f); }
        if (now(6.0f)) for (Block& b : block_) if (!b.on) { b = { true, made_, 252, 0 }; break; }
        if (round_ >= 9) round_ = 0;
        for (Block& b : block_) if (b.on)
        {
            float h = 0, a = 0; if (b.fly < 1) { b.fly += dt / 0.6f; const float k = std::fmin(1.0f, b.fly); b.x = 252 - 78 * k; h = 88 * k * (1 - k) - 6 * k; a = -0.30f * std::sin(3.14159f * k); } else { b.x -= 24 * dt; h = -6; }
            if (b.x < -40) { b.on = false; continue; } spin(P_PILE0 + b.c, b.x, y - h, 36, 18, a, 0.65f);
        }
        if (round_ < 6) { right_ = 290; spin(P_PILE0 + (round_ < 3.5f ? 5 : made_), 252 + 62 * (1 - smooth(0.2f, 1.6f, round_)), y, 36, 18, 0, 0.65f); right_ = VW; }
        put(P_STAMP, 220, 172 + 43 * down_, 256, 237, 332);
    }
    // Now and then: from the left box to the right one, slowly
    void arm(float dt)
    {
        struct Stop { float t, x, y; }; static const Stop way[9] = { { 0, 784, 268 }, { 1.4f, 752, 304 }, { 2.4f, 752, 346 }, { 3.4f, 752, 304 }, { 5.4f, 827, 304 }, { 6.4f, 827, 346 }, { 7.4f, 827, 304 }, { 8.8f, 784, 268 }, { 99, 784, 268 } };
        if (move_ < 0) { if ((rest_ -= dt) <= 0) { move_ = 0; held_ = (int)(3.99f * random()); } } else if ((move_ += dt) > 9) { move_ = -1; rest_ = 9 + 9 * random(); }
        const float t = std::fmax(0.0f, move_); int i = 0; while (i < 7 && t >= way[i + 1].t) ++i; const float k = smooth(way[i].t, way[i + 1].t, t); tipX_ = way[i].x + (way[i + 1].x - way[i].x) * k; tipY_ = way[i].y + (way[i + 1].y - way[i].y) * k;
        const float x0 = 694, y0 = 250, dx = tipX_ - x0, dy = tipY_ - y0, l1 = 72, l2 = 92, d = clamp(std::sqrt(dx * dx + dy * dy), 30, l1 + l2 - 1), a1 = std::atan2(dy, dx) - std::acos(clamp((l1 * l1 + d * d - l2 * l2) / (2 * l1 * d), -1, 1)), ex = x0 + l1 * std::cos(a1), ey = y0 + l1 * std::sin(a1), a2 = std::atan2(tipY_ - ey, tipX_ - ex);
        if (t > 2.4f && t < 6.4f) spin(P_PILE0 + held_, tipX_, tipY_ + 13, 36, 18, 0, 0.65f, 1, 337);
        spin(P_ARM2, ex, ey, 32, 32, a2, 0.62f, 1, 337); spin(P_ARM1, x0, y0, 32, 32, a1, 0.62f);
    }

    // --- the sign over the belt: next pad, three lamps = how many may still fall down
    void sign(const Shown& p, float dt)
    {
        const Game& g = p.g; const int n = p.running ? g.next : 0; if (n != next_) { next_ = n; nextIn_ = 1; } nextIn_ = std::fmax(0.0f, nextIn_ - 3 * dt); if (n) put(P_NEXT0 + n - 1, 442, 18 - 70 * nextIn_ * nextIn_, 256, 21, 85, true);
        static const uint32_t c[3] = { 0xFF2C18, 0xFFB81C, 0x40E060 }; for (int i = 0; i < 3; ++i) { const bool lit = p.running && i < 3 - g.misses; if (lit) { const float x = 586 + 25 * (float)i; glow(x, 53, 9, 9, c[i], 0.9f); glow(x, 53, 18, 18, c[i], 0.25f); } }
    }

    // A strip of barrier tape hangs from the end of every belt and shows where a pad comes down; the one of the pad on its way is brighter
    void tapes(const Shown& p, float dt)
    {
        for (int l = 0; l < kLanes; ++l)
        {
            const bool mine = p.known && p.g.colour && p.g.lane == l; gust_[l] = mine && p.g.fall >= 0 ? 1.0f : std::fmax(0.0f, gust_[l] - 0.9f * dt); lit_[l] += ((mine ? 1.0f : 0.0f) - lit_[l]) * std::fmin(1.0f, 8 * dt); if (mine) laneC_[l] = kPadColour[p.g.colour];
            const float f = (float)l, mid = 500 + (f - 1.5f) * 75, much = 3.5f + 6 * gust_[l]; const int alpha = 150 + (int)(106 * lit_[l]); const uint32_t red = light(0xD23222), white = light(0xEEEAE0);
            for (int y = 363; y < 462; ++y)
            {
                const float k = (float)(y - 363) / 99, x = mid + k * std::sqrt(k) * much * std::sin(1.5f * time_ + 1.9f * f - 1.6f * k), wide = 6.5f - 1.3f * k * (1 + std::sin(1.1f * time_ + 2.3f * f + 3 * k)); const int turn = (int)(30 * std::sin(1.1f * time_ + 2.3f * f + 3 * k) * k);
                for (int i = (int)std::floor(x - wide); i <= (int)std::ceil(x + wide); ++i) { const float in = clamp(wide + 0.5f - std::fabs((float)i - x), 0, 1); if (in <= 0) continue; const int s = (y + i - (int)x) % 22; uint32_t c = s < 11 ? red : white; c = turn < 0 ? dim(c, 256 + 2 * turn) : c; uint32_t& o = px[y * VW + i]; o = mixc(o, c, (int)(in * (float)alpha)); }
            }
        }
    }

    // --- pads and sled
    void pads(const Shown& p, float dt)
    {
        const Game& g = p.g;
        for (Loose& l : loose_) if (l.on)
        {
            l.vy += 1500 * dt; l.x += l.vx * dt; l.y += l.vy * dt; l.a += l.va * dt;
            if (l.y > 486 && l.vy > 0) { l.y = 486; l.vy *= -0.5f; ++l.hits; for (int i = 0; i < 5; ++i) dust(l.x + rnd(20), 500, rnd(90), -20); if (l.hits > 2) { l.on = false; for (int i = 0; i < 22; ++i) shard(l.x + rnd(24), 492 + rnd(8), rnd(260), -80 - 260 * random(), kPadColour[l.c]); continue; } }
            shade(l.x, 506, 34, 7, 0.4f); spin(P_PILE0 + l.c - 1, l.x, l.y, 36, 18, l.a, 1);
        }
        if (p.known && g.colour && g.fall < 0)
        {
            const float z = 12 + 13 * (1 - g.way), size = 12 / z, x = 500 + ((float)g.lane - 1.5f) * 75 * size, y = 3969 / z - 8.8f;
            shade(x, y - 8 * size, 44 * size, 10 * size, 0.5f); spin(P_PAD0 + g.colour - 1, x, y, 120, 126, 0, size / 3); if (g.way < 0.18f) glow(x, y - 14 * size, 50 * size, 34 * size, 0xFF6010, 0.5f * (1 - g.way / 0.18f));
        }
        const float mid = middle(); shade(mid, 518, 168, 9, 0.5f); put(P_SLED, mid - 0.5f * (float)kPlace[P_SLED].w, 476);
        hop_ = std::fmax(0.0f, hop_ - 5.5f * dt);
        for (int s = 0; s < kStacks; ++s)
        {
            xo_[s] -= xo_[s] * std::fmin(1.0f, 13 * dt); squash_[s] = std::fmax(0.0f, squash_[s] - 5 * dt); const float sq = 4 * squash_[s] * std::sin(squash_[s] * 9);
            const bool aimed = p.known && g.colour && g.lane + kStacks - 1 - g.sled == s; aim_[s] += ((aimed ? 1.0f : 0.0f) - aim_[s]) * std::fmin(1.0f, 16 * dt); if (aimed) aimC_ = kPadColour[g.colour];
            if (aim_[s] > 0.03f) { const float x = sx(s) + xo_[s], y = topY(g, s) + (g.height[s] ? 14.0f : 12.0f); glow(x, 484, 50, 14, aimC_, 0.75f * aim_[s]); glow(x, y, 58, 34, aimC_, 0.55f * aim_[s]); }
            boost_ = dim(0xFFFFFF, (int)(58 * aim_[s]));
            for (int k = 0; k < g.height[s] && p.known; ++k)
            {
                float &o = yo_[s][k], &v = yv_[s][k]; if (o < 0) { v += 1500 * dt; o += v * dt; if (o >= 0) { o = 0; v = 0; squash_[s] = 0.6f; } }
                const float h = (float)k, y = 454 - 15 * h + o + sq * (h + 1) / (float)g.height[s] - (s == 0 && xo_[0] > 4 ? 60 * std::sin(3.14159f * clamp(xo_[0] / (75.0f * (kStacks - 1)), 0, 1)) : 0), x = sx(s) - 36 + xo_[s] + lean_ * h * h * 0.12f; const int c = g.dead[s][k] ? 5 : g.pile[s][k] - 1;
                if (c >= 0) { put(P_PILE0 + c, x, y, 256, 0, VH, g.dead[s][k]); if (g.dead[s][k]) glow(x + 36, y + 17, 52, 26, 0xFFFFD0, 0.6f); }
            }
            boost_ = 0;
        }
        if (p.known && g.colour && g.fall >= 0) { const float t = std::fmin(1.0f, g.fall / kFallEnd), y = 292 + 162 * t * t; spin(P_PILE0 + g.colour - 1, 500 + ((float)g.lane - 1.5f) * 75, y + 18, 36, 18, 0.22f * std::sin(t * 3.14159f) * (g.lane & 1 ? 1 : -1), 1); }
    }

    // --- names with the time that each instrument has left, points
    void plates(const Shown& p)
    {
        static const int at[4][2] = { { 8, 450 }, { 8, 484 }, { 874, 450 }, { 874, 484 } };
        for (int i = 0; i < 4; ++i)
        {
            const float left = p.running ? p.g.life[i] : 0; const bool dark = left < 6 && (int)(left * 3) % 2 == 0; const int n = dark ? 0 : (int)std::ceil(left / kLife * 12), x = at[i][0], y = at[i][1]; put(P_PLATE0 + i * 2 + (left > 0), (float)x, (float)y, 256, 0, VH, true);
            for (int k = 0; k < 12; ++k) block(x + 6 + 9 * k, y + 20, x + 13 + 9 * k, y + 25, k < n ? kPadColour[i + 1] : dim(kPadColour[i + 1], 44));
        }
    }
    void number(int n, float right, float y, int least) { for (int i = 0; n > 0 || i < least; ++i, n /= 10) put(P_DIGIT0 + n % 10, right - 13.0f * (float)(i + 1), y, 256, 0, VH, true); }
    void numbers(const Shown& p, float dt)
    {
        best = std::max(best, p.g.score); put(P_SCORE, 8, 6, 256, 0, VH, true); number(p.g.score, 188, 10, 1); if (p.running && p.g.full()) put(P_TIMES, 62, 10, 256, 0, VH, true);      // all four play: double points
        put(P_LEVEL, 760, 6, 256, 0, VH, true); number(p.g.level, 846, 10, 1); number(best, 983, 10, 1);
        if (p.comboLeft > 0) { comboUp_ += dt; put(P_COMBO0 + p.combo - 1, middle() - 75, 372 - 14 * smooth(0, 1.4f, comboUp_), (int)(256 * std::fmin(1.0f, p.comboLeft * 3)), 0, VH, true); } else comboUp_ = 0;
    }
};

} // namespace belt
