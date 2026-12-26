// space_view.h - draws the flight: a world that rolls away below, ships, shots, explosions. Draft.
//
// The ground is a drum: the camera hangs above it and looks down at a slant. What a line of the picture shows of the drum never
// changes, so a table says for each line how far round the drum it lies and how wide a pixel is there. Bent a little towards the
// sides and tilted while you steer, this looks like a planet. No allocation, no files.
#pragma once
#include <cmath>
#include <cstdint>
#include "space_game.h"
#include "space_pictures.h"
#include "space_icons.h"

namespace space {

constexpr int   W = 492, H = 229, kMore = 48;             // kMore: lines above and below the picture, because it is bent
constexpr float R = 60, kCam = 14, kDown = 0.855f, kF = 262, kMidX = W * 0.5f, kMidY = H * 0.5f;
constexpr float kTexel = 12;                              // points of the ground picture for one unit

struct Look { uint32_t haze, wall, wallDark, roof, line; };
static const Look kLook[3] = { { 0xFFE8D0, 0xB08C64, 0x74543C, 0x58B850, 0x8C6C4C }, { 0xC04018, 0x74485A, 0x40283C, 0xFF8820, 0x5A3448 }, { 0x54287C, 0x525C90, 0x2C3054, 0x7480B8, 0xFFE088 } };

static inline uint32_t mix(uint32_t a, uint32_t b, int f)
{
    return (((a & 0xFF00FF) * (uint32_t)(256 - f) + (b & 0xFF00FF) * (uint32_t)f) >> 8 & 0xFF00FF) | (((a & 0x00FF00) * (uint32_t)(256 - f) + (b & 0x00FF00) * (uint32_t)f) >> 8 & 0x00FF00);
}

struct View
{
    uint32_t px[W * H];
    struct Line { float d; int v, s, mist; } line[H + 2 * kMore];         // place on the drum; in points of the picture, 16.16
    int horizon = 0;                                      // the first line of the ground
    int shift[W];
    float cam = 0;

    View()
    {
        for (int i = 0; i < H + 2 * kMore; ++i)
        {
            const float a = kDown + std::atan((i - kMore + 0.5f - kMidY) / kF), dy = -std::sin(a), dz = std::cos(a), c = R + kCam;
            const float b = c * dy, q = b * b - (c * c - R * R);
            Line& l = line[i]; l = { -1, 0, 0, 0 };
            if (q <= 0 || dy > 0) { horizon = i - kMore + 1; continue; }
            const float t = -b - std::sqrt(q), z = t * dz, y = c + t * dy, d = R * std::atan2(z, y);
            l.d = d; l.v = (int)(d * kTexel); l.s = (int)(t * std::cos(a - kDown) / kF * kTexel * 65536); l.mist = (int)(230 * Game::limit((d - 22) / 14, 0, 1));
        }
    }

    struct Spot { float x, y, size; int clip; };          // size: pixels for one unit
    Spot spot(float x, float d, float h) const
    {
        const float a = d / R, z = (R + h) * std::sin(a), y = (R + h) * std::cos(a) - R - kCam;
        const float deep = z * std::cos(kDown) - y * std::sin(kDown), up = z * std::sin(kDown) + y * std::cos(kDown);
        const float s = kF / (deep < 1 ? 1 : deep), sx = kMidX + (x - cam) * s;
        const int at = shift[sx < 0 ? 0 : sx >= W ? W - 1 : (int)sx];
        return { sx, kMidY - up * s + (float)at, s, d > 36.5f ? horizon + at : H };
    }

    void sprite(int id, float x, float y, float width, int clip, uint32_t tint = 0, int f = 0)      // x, y: the middle
    {
        if (width < 1.5f || width > 700 || x + width * 0.5f < 0 || x - width * 0.5f > W) return;
        const Sprite* s = &kSprites[kFirst[id]];
        for (int n = kFirst[id + 1] - kFirst[id]; n > 1 && s[1].w >= width; --n) ++s;
        const float high = width * s->h / s->w, x0 = x - width * 0.5f, y0 = y - high * 0.5f;
        int a = (int)std::ceil(x0 - 0.5f), b = (int)std::ceil(x0 + width - 0.5f), t = (int)std::ceil(y0 - 0.5f), u = (int)std::ceil(y0 + high - 0.5f);
        if (a < 0) a = 0;
        if (b > W) b = W;
        if (t < 0) t = 0;
        if (u > clip) u = clip;
        if (u > H) u = H;
        if (a >= b || t >= u) return;
        uint32_t own[64]; const uint32_t* pal = kPal[s->pal];
        if (f) { for (int i = 2; i < 64; ++i) own[i] = mix(pal[i], tint, f); pal = own; }
        const int step = (int)(s->w * 65536.0f / width), u0 = (int)((a + 0.5f - x0) * step), down = (int)(s->h * 65536.0f / high); int v0 = (int)((t + 0.5f - y0) * down);
        for (int j = t; j < u; ++j, v0 += down)
        {
            const int v = v0 >> 16; const uint8_t* row = (const uint8_t*)kPixels + s->at + (v < s->h ? v : s->h - 1) * s->w; uint32_t* p = px + j * W + a; int q = u0;
            for (int i = a; i < b; ++i, ++p, q += step) { const int k = q >> 16; if (k >= s->w) break; if (row[k]) *p = pal[row[k]]; }
        }
    }

    void icon(int what, float x, float y, float width, int clip, bool grey = false)              // x, y: the middle
    {
        const int n = (int)(width + 0.5f), x0 = (int)std::floor(x - width * 0.5f + 0.5f), y0 = (int)std::floor(y - width * 0.5f + 0.5f); if (n < 4 || n > 200) return;
        for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i)
        {
            const int a = x0 + i, b = y0 + j; const char c = kIcon[what][j * 16 / n][i * 16 / n]; if (c == '.' || a < 0 || b < 0 || a >= W || b >= H || b >= clip) continue;
            px[b * W + a] = grey ? mix(px[b * W + a], c == 'k' ? 0x100C24 : 0x50587C, 150) : iconColour(c);
        }
    }
    // an extra flies in a bubble, so that it cannot be taken for a shot
    void bubble(float x, float y, float r, int clip, uint32_t c)
    {
        for (int j = (int)(y - r); j <= (int)(y + r); ++j) for (int i = (int)(x - r); i <= (int)(x + r); ++i)
        {
            if (i < 0 || j < 0 || i >= W || j >= H || j >= clip) continue; const float q = ((i - x) * (i - x) + (j - y) * (j - y)) / (r * r); if (q > 1) continue;
            uint32_t& p = px[j * W + i]; p = q > 0.80f ? c : mix(p, 0x181040, 165);
        }
    }

    void quad(const Spot (&p)[4], uint32_t c, int f = 256)            // four corners in turn
    {
        float top = 1e9f, low = -1e9f; for (const Spot& s : p) { top = s.y < top ? s.y : top; low = s.y > low ? s.y : low; }
        int a = (int)std::ceil(top - 0.5f), b = (int)std::ceil(low - 0.5f);
        if (a < 0) a = 0;
        if (b > p[0].clip) b = p[0].clip;
        if (b > H) b = H;
        for (int y = a; y < b; ++y)
        {
            const float at = y + 0.5f; float l = 1e9f, r = -1e9f;
            for (int i = 0; i < 4; ++i) { const Spot &m = p[i], &n = p[(i + 1) & 3]; if ((m.y <= at) == (n.y <= at)) continue; const float x = m.x + (n.x - m.x) * (at - m.y) / (n.y - m.y); l = x < l ? x : l; r = x > r ? x : r; }
            int i = (int)std::ceil(l - 0.5f), e = (int)std::ceil(r - 0.5f);
            if (i < 0) i = 0;
            if (e > W) e = W;
            uint32_t* q = px + y * W;
            if (f >= 256) for (; i < e; ++i) q[i] = c; else for (; i < e; ++i) q[i] = mix(q[i], c, f);
        }
    }

    void ground(const Game& g)
    {
        const int w = g.world % 3; uint32_t pal[8][256]; const Look& l = kLook[w];
        const int glow = w == 1 ? (int)(40 + 38 * std::sin(g.time * 3.2)) : 0;
        for (int i = 0; i < 256; ++i)
        {
            uint32_t c = kGroundPal[w][i];
            if (glow && (c >> 16) > 0xB0 && (c & 255) < 0x80) c = mix(c, 0xFFF0A0, glow);
            for (int m = 0; m < 8; ++m) pal[m][i] = mix(c, l.haze, m * 32);
        }
        const uint8_t* big = (const uint8_t*)kGround[w]; const uint8_t* part[3] = { big, big + 512 * 512, big + 512 * 512 + 256 * 256 };
        const int go = (int)std::fmod(g.way * kTexel, 512.0), side = (int)(cam * kTexel * 65536), tall = horizon < 1 ? 1 : horizon;
        for (int x = 0; x < W; ++x)
        {
            uint32_t* p = px + x; const int up = shift[x]; int y = 0; const int hor = horizon + up; const int sx = (x + (int)(cam * 2.5f) + 512) & 511;
            for (; y < hor && y < H; ++y, p += W) { int v = 79 - (hor - 1 - y) * 79 / (tall + 14); if (v < 0) v = 0; *p = kSkyPal[w][((const uint8_t*)kSky[w])[v * 512 + sx]]; }
            for (; y < H; ++y, p += W)
            {
                const Line& a = line[y - up + kMore]; const int u = side + (int)((x - kMidX) * a.s), v = a.v + go, small = a.s < 85000 ? 0 : a.s < 125000 ? 1 : 2, n = 511 >> small;
                *p = pal[a.mist >> 5][part[small][((v >> small) & n) << (9 - small) | ((u >> (16 + small)) & n)]];
            }
        }
    }

    void shadow(float x, float d, float r)
    {
        if (d > 34) return;
        const Spot s = spot(x, d, 0); const float w = r * s.size, h = w * 0.55f;
        for (int y = (int)(s.y - h); y <= (int)(s.y + h); ++y) if (y >= 0 && y < H)
        {
            const float k = (y - s.y) / h, e = 1 - k * k; if (e <= 0) continue; const float q = w * std::sqrt(e);
            for (int i = (int)(s.x - q) < 0 ? 0 : (int)(s.x - q); i < s.x + q && i < W; ++i) px[y * W + i] = mix(px[y * W + i], 0x100820, 90);
        }
    }

    void pillar(const Block& b, const Look& l, int world)                      // foot, shaft, head
    {
        Block p = b; p.pillar = false; const float in = 0.28f;
        if (b.tall > 2) { p.w = b.w - in; p.d = b.d + in; p.l = b.l - 2 * in; p.tall = b.tall - 1; }
        const auto ring = [&](float from, float h) { Block q = b; q.pillar = false; q.lift = from; q.tall = h; blocks(q, l, world); };
        Block foot = b; foot.pillar = false; foot.tall = b.tall < 0.9f ? b.tall : 0.9f; blocks(foot, l, world);
        if (b.tall > 2) { blocks(p, l, world, true); ring(b.tall - 1, 1); }
    }

    void blocks(const Block& b, const Look& l, int world, bool shaft = false)
    {
        if (b.pillar) { pillar(b, l, world); return; }
        if (b.d > 45) return;
        const float near_ = b.d < 1 ? 1 : b.d, mid = b.d + b.l * 0.5f, w2 = b.w * b.top, l2 = b.l * 0.5f * b.top;
        const int fog = (int)(230 * Game::limit((b.d - 22) / 16, 0, 1)); const auto c = [&](uint32_t v) { return mix(v, l.haze, fog); };
        const auto at = [&](float u, float v, int face) {          // face 0: front, 1: the side you see; u along the foot, v = height, 0 .. 1
            const float half = b.w + (w2 - b.w) * v, front = near_ + (mid - l2 - near_) * v, back = b.d + b.l + (mid + l2 - b.d - b.l) * v, s = b.x < cam ? 1.f : -1.f;
            return face ? spot(b.x + s * half, front + (back - front) * u, b.lift + b.tall * v) : spot(b.x - half + 2 * half * u, front, b.lift + b.tall * v); };
        const auto patch = [&](int face, float u0, float u1, float v0, float v1, uint32_t col) { const Spot q[4] = { at(u0, v0, face), at(u1, v0, face), at(u1, v1, face), at(u0, v1, face) }; quad(q, col); };
        const bool city = world == 2;
        for (int face = 1; face >= 0; --face)
        {
            const uint32_t wall = c(face ? l.wallDark : l.wall); patch(face, 0, 1, 0, 1, wall);
            if (shaft)                                    // light from the left: it looks round; bands show how it comes nearer
            {
                if (!face) { patch(0, 0.12f, 0.40f, 0, 1, c(mix(l.wall, 0xFFFFFF, 70))); patch(0, 0.74f, 1, 0, 1, c(mix(l.wall, l.wallDark, 170))); }
                const uint32_t band = world == 2 ? 0x60F0FF : world == 1 ? ((int)blink & 1 ? 0xFFC040 : 0xFF7818) : 0x5CA048;
                for (int r = 1; r < 4; ++r) patch(face, 0, 1, r / 4.0f - 0.022f, r / 4.0f + 0.022f, c(face ? mix(band, l.wallDark, 120) : band));
                continue;
            }
            const int rows = (int)(b.tall * (city ? 1.7f : 1.3f)) + 1, cols = city ? (face ? 3 : (int)(b.w * 1.6f) + 2) : 1;
            for (int r = 0; r < rows; ++r) for (int k = 0; k < cols; ++k)
            {
                const uint32_t dice = (b.seed + r * 7919u + k * 104729u + face * 31u) * 2654435761u >> 24;
                if (!city) patch(face, 0, 1, (r + 0.65f) / rows, (r + 0.9f) / rows, c(mix(face ? l.wallDark : l.line, 0x201018, 60)));
                else if (dice < 170) patch(face, (k + 0.25f) / cols, (k + 0.75f) / cols, (r + 0.3f) / rows, (r + 0.7f) / rows, c(face ? mix(l.line, l.wallDark, 120) : dice < 40 ? 0x70E8FF : l.line));
            }
        }
        if (shaft) return;
        const float up = b.lift + b.tall;
        const Spot roof[4] = { spot(b.x - w2, mid - l2, up), spot(b.x + w2, mid - l2, up), spot(b.x + w2, mid + l2, up), spot(b.x - w2, mid + l2, up) }; quad(roof, c(l.roof));
        if (b.tall > 2 || b.lift > 3) { const float i = 0.72f; const Spot in[4] = { spot(b.x - w2 * i, mid - l2 * i, up), spot(b.x + w2 * i, mid - l2 * i, up), spot(b.x + w2 * i, mid + l2 * i, up), spot(b.x - w2 * i, mid + l2 * i, up) }; quad(in, c(city ? ((int)blink & 1 ? 0xFF4050 : 0x90283C) : world ? 0xFFF090 : 0x88DC68)); }
    }

    void beam(float x, float from, float to, float h, float half, uint32_t c, int f = 256)
    {
        while (from < to) { const float e = from + (from < 20 ? 3.0f : 5.0f), t = e < to ? e : to; const Spot q[4] = { spot(x - half, from, h), spot(x + half, from, h), spot(x + half, t, h), spot(x - half, t, h) }; quad(q, c, f); from = t; }
    }

    void bar(int x, int y, int w, int h, uint32_t c) { for (int j = y; j < y + h; ++j) for (int i = x; i < x + w; ++i) px[j * W + i] = c; }

    double blink = 0;
    void draw(const Game& g)
    {
        blink = g.time * 3; cam = g.x * 0.42f;
        const float jolt = g.shake > 0 ? std::sin((float)g.time * 71) * g.shake * 9 : 0, tilt = -g.bank * 0.034f;
        for (int x = 0; x < W; ++x) { const float k = x - kMidX; int s = (int)std::floor(k * k * 0.00026f + k * tilt + jolt + 0.5f); shift[x] = s < -kMore ? -kMore : s > kMore - 4 ? kMore - 4 : s; }
        ground(g);
        const int w = g.world % 3; const Look& l = kLook[w];

        struct Item { float d; short kind, n; } item[256]; int n = 0;             // from far to near
        const auto add = [&](float d, int kind, int i) { if (n < 256) { int k = n++; while (k > 0 && item[k - 1].d < d) { item[k] = item[k - 1]; --k; } item[k] = { d, (short)kind, (short)i }; } };
        if (w == 0) for (int i = 0; i < 6; ++i) { const double k = g.way * 1.25 / 60 + i / 6.0; const int turn = (int)k; add((float)(60 * (1 - (k - turn))) - 4, 0, i + 8 * (turn & 63)); }
        for (int i = 0; i < kBlocks; ++i) if (g.block[i].on) { const Block& b = g.block[i]; if (b.pillar) shadow(b.x, b.d + 1.4f, b.w * 1.7f); const float d = b.d + b.l * 0.5f; add(b.tall < 2 && b.lift < 3 && d < kMe + 1 ? kMe + 1 : d, 1, i); }      // you fly above the low ones
        for (int i = 0; i < kFoes; ++i) if (g.foe[i].on) { if (g.foe[i].kind != Gun) shadow(g.foe[i].x, g.foe[i].d, g.foe[i].kind == Boss ? 5.0f : g.foe[i].kind == Tank ? 1.9f : 0.9f); add(g.foe[i].d, 2, i); }
        for (int i = 0; i < kBullets; ++i) if (g.bullet[i].on) add(g.bullet[i].d, 3, i);
        for (int i = 0; i < kShots; ++i) if (g.shot[i].on) add(g.shot[i].d, 4, i);
        for (int i = 0; i < kBlasts; ++i) if (g.blast[i].on) add(g.blast[i].d - 0.5f, 5, i);
        for (int i = 0; i < kPods; ++i) if (g.pod[i].on) add(g.pod[i].d, 6, i);
        if (g.state != State::Over) { shadow(g.x, kMe, 1.1f); add(kMe, 7, 0); }

        for (int k = 0; k < n; ++k)
        {
            const int i = item[k].n; const float d = item[k].d;
            if (d < 1.5f) continue;
            const auto misty = [&](float at) { return (int)(200 * Game::limit((at - 26) / 26, 0, 1)); };
            switch (item[k].kind)
            {
            case 0: { const uint32_t r = (uint32_t)i * 2654435761u; const Spot s = spot((float)(r >> 20 & 63) * 0.8f - 25, d, 0.9f); sprite(kCloud0 + (r >> 27 & 1), s.x, s.y, kMetres[kCloud0] * s.size * (0.7f + (r >> 28) * 0.05f), s.clip, l.haze, misty(d)); break; }
            case 1: blocks(g.block[i], l, w); break;
            case 2:
            {
                const Foe& f = g.foe[i]; const Spot s = spot(f.x, f.d, f.h); int id = 0; const int t = (int)(g.time * 12);
                switch (f.kind) { case Dart: id = kDart1 - (f.bank > 0.35f) + (f.bank < -0.35f); break; case Disc: id = kDisc0 + (t & 3); break; case Mine: id = kMine0 + (t / 2 & 3); break; case Tank: id = kTank0; break; case Gun: id = kGun0; break;
                    default: id = w == 0 ? kRay0 + (t / 4 & 1) : w == 1 ? kCrab0 + (t / 5 & 1) : kCore0 + (t / 2 & 3); }
                const bool hot = f.flash > 0; sprite(id, s.x, s.y, kMetres[id] * s.size, s.clip, hot ? 0xFFFFFF : l.haze, hot ? (f.kind == Boss ? 70 : 170) : misty(f.d)); break;
            }
            case 3: { const Bullet& b = g.bullet[i]; const Spot s = spot(b.x, b.d, b.h); const int id = kShot0 + b.look; sprite(id, s.x, s.y, kMetres[id] * s.size * ((int)(g.time * 20 + i) & 1 ? 1.15f : 0.95f), s.clip); break; }
            case 4: { const Shot& o = g.shot[i]; beam(o.x, o.d - 1.1f, o.d + 1.1f, kHigh, 0.17f, 0xFF9020); beam(o.x, o.d - 0.7f, o.d + 1.0f, kHigh, 0.08f, 0xFFFFD0); break; }
            case 5: { const Blast& b = g.blast[i]; const Spot s = spot(b.x, b.d, b.h); const int f = (int)(b.age / 0.55f * 9); sprite(kBlast0 + (f > 8 ? 8 : f), s.x, s.y, kMetres[kBlast0] * b.size * s.size, s.clip); break; }
            case 6: { const Pod& p = g.pod[i]; const Spot s = spot(p.x, p.d, kHigh); static const uint32_t kRim[3] = { 0xFFC040, 0x60FFA8, 0xFF80A8 }; const float r = 1.35f * s.size * (1 + 0.08f * std::sin((float)g.time * 9)); bubble(s.x, s.y, r, s.clip, (int)(g.time * 6) & 1 ? 0xFFFFFF : kRim[p.what]); icon(p.what, s.x, s.y, 1.35f * r, s.clip); break; }
            default:
                if (g.safe <= 0 || ((int)(g.time * 16) & 1))
                {
                    const Spot s = spot(g.x, kMe, kHigh); int f = 4 - (int)std::floor(g.bank * 4 + 0.5f); f = f < 0 ? 0 : f > 8 ? 8 : f;
                    const Spot j[4] = { spot(g.x - 0.62f, kMe - 1.0f, kHigh), spot(g.x - 0.3f, kMe - 1.0f, kHigh), spot(g.x - 0.42f, kMe - 1.3f - 0.3f * ((int)(g.time * 30) & 1), kHigh), spot(g.x - 0.5f, kMe - 1.3f, kHigh) }, r[4] = { spot(g.x + 0.62f, kMe - 1.0f, kHigh), spot(g.x + 0.3f, kMe - 1.0f, kHigh), spot(g.x + 0.42f, kMe - 1.3f - 0.3f * ((int)(g.time * 30) & 1), kHigh), spot(g.x + 0.5f, kMe - 1.3f, kHigh) };
                    if (std::fabs(g.bank) < 0.5f) { quad(j, 0x80F0FF, 200); quad(r, 0x80F0FF, 200); }
                    sprite(kShip0 + f, s.x, s.y, kMetres[kShip0] * s.size, H);
                }
            }
        }
        if (g.bombAt > 0) { const float t = 1 - g.bombAt / 0.4f; const Spot s = spot(g.bombX, kMe + 13 * t, kHigh * (1 - t * t)); sprite(kMine0, s.x, s.y, 1.2f * s.size, H); }
        if (g.ring > 0) { const float q = 1 - g.ring / 0.6f; const int f = (int)(230 * (1 - q)); for (int i = 0; i < 40; ++i) { const float a = i * 0.15708f, c = a + 0.15708f, o = 3 + 14 * q, in = o - 1.6f; const Spot p[4] = { spot(g.ringX + std::cos(a) * in, g.ringD + std::sin(a) * in, 0.3f), spot(g.ringX + std::cos(a) * o, g.ringD + std::sin(a) * o, 0.3f), spot(g.ringX + std::cos(c) * o, g.ringD + std::sin(c) * o, 0.3f), spot(g.ringX + std::cos(c) * in, g.ringD + std::sin(c) * in, 0.3f) }; quad(p, 0xFFF0C0, f); } }

        if (g.state == State::Fly)                        // shields and bombs that are left, as pictures; strength of a boss
        {
            const bool last = g.shield == 1 && ((int)(g.time * 5) & 1);                  // the last shield blinks
            for (int i = 0; i < kShield; ++i) icon(1, 16.0f + i * 18, H - 14, 16, H, i >= g.shield || last);
            for (int i = 0; i < kBombs; ++i) icon(2, W - 14.0f - i * 18, H - 14, 16, H, i >= g.bombs);
            if (const Foe* b = g.boss()) { bar(145, 7, 202, 7, 0x101028); bar(146, 8, 200, 5, 0x502038); bar(146, 8, b->hp > 0 ? 200 * b->hp / b->most : 0, 5, 0xFF4870); }
        }
        if (g.change > 0) { const int f = (int)(256 * Game::limit(g.change, 0, 1)); for (uint32_t& p : px) p = mix(p, 0xFFFFFF, f); }
    }
};

} // namespace space
