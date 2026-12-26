// road_view.h - draws COAST RUN live: road with bends and hills, scenery, cars.
//
// The road is a row of short pieces. Each piece is projected (nearer = larger), then filled line by line from
// near to far; what lies behind a crest is left out. Scenery and cars follow from far to near.
// No allocation, no files. Pictures come from road_pictures.h (made by art/road_pictures.py).
#pragma once
#include <cmath>
#include <cstdint>
#include "racer_game.h"
#include "road_pictures.h"

namespace road {

constexpr int   W = 492, H = 229;                         // the field; shown at double size
constexpr float kMid = W * 0.5f, kHor = 75.0f;            // middle, horizon
constexpr float kD = 300.0f;                              // pixels for one metre at a distance of one metre
constexpr float kEye = 4.3f, kHalfRoad = 6.0f;            // height of the eye, half the road in metres
constexpr float kOwn = 9.5f;                              // the own car is this far in front of the eye
constexpr float kLen = 3.5f;                              // one piece of road in metres
constexpr int   kPieces = 96;                             // how far you can see
constexpr float kSharp = 1.0f / 190.0f;                   // sharpest bend

enum Kind { Plain, Field, City };
struct Look
{
    uint32_t ground[2], kerb[2], road[2], haze, back, front, snow, water;
    int side;                                             // where the water is: -1 left, 1 right
    Kind kind;
    float hill;                                           // how hilly
    int dust;
};
static const Look kLook[8] = {
    { { 0xF2D8A4, 0xE8CB92 }, { 0xEC3C42, 0xFAF6F0 }, { 0x74747E, 0x6C6C76 }, 0xD8ECF4, 0x5C9C98, 0x2E7C50, 0, 0x1E9CC8, -1, Plain, 0.45f, 0 },     // coast
    { { 0x6CBC4C, 0x60B044 }, { 0xFACE28, 0x283C78 }, { 0x74706E, 0x6B6765 }, 0xBCE0F2, 0x6FB0BC, 0x3C8C58, 0, 0, 0, Plain, 0.95f, 1 },            // country
    { { 0xE0944C, 0xD48842 }, { 0xF4E4C8, 0xA43C28 }, { 0x7C6C6C, 0x746464 }, 0xFFC890, 0xB45C5C, 0x8C3C3C, 0, 0, 0, Plain, 0.80f, 0 },            // desert
    { { 0x34305C, 0x2E2A54 }, { 0xFF50AA, 0x40E0F0 }, { 0x3C3A54, 0x36344E }, 0x7C2C74, 0x3A2468, 0x1E1440, 0, 0, 0, City, 0.30f, 3 },             // city
    { { 0x5CB850, 0x52AC48 }, { 0xF07828, 0xFAFAFA }, { 0x7A7876, 0x716F6D }, 0xD4E8F0, 0x86BCC0, 0x4C9860, 0, 0x4CA4D4, 1, Field, 0.12f, 1 },      // tulips
    { { 0xB08C44, 0xA4803C }, { 0xF4ECD8, 0x9C4424 }, { 0x6C6668, 0x645E60 }, 0xF4CCA0, 0xA87C80, 0x945030, 0, 0, 0, Plain, 1.05f, 0 },            // autumn
    { { 0xDCE8FA, 0xCCDAF4 }, { 0x4682FA, 0xFAFAFF }, { 0x50546E, 0x4A4E68 }, 0x8894CC, 0x4A5296, 0x3E4686, 0xE2ECFF, 0, 0, Plain, 1.25f, 2 },     // winter
    { { 0x3C8848, 0x347C40 }, { 0xFFD23C, 0x7C2C5C }, { 0x625C62, 0x5A545A }, 0xFFB47C, 0x8C4C78, 0x2C5454, 0, 0x2C9CA4, 1, Plain, 1.00f, 1 },      // jungle
};

static inline uint32_t mix(uint32_t a, uint32_t b, int f)  // f = 0 .. 256
{
    const uint32_t rb = ((a & 0xFF00FF) * (256 - f) + (b & 0xFF00FF) * f) >> 8 & 0xFF00FF;
    const uint32_t g = ((a & 0x00FF00) * (256 - f) + (b & 0x00FF00) * f) >> 8 & 0x00FF00;
    return rb | g;
}
static inline float limit(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float soft(float t) { t = limit(t, 0, 1); return t * t * (3 - 2 * t); }

struct View
{
    uint32_t px[W * H];                                   // 0xRRGGBB, line by line
    float turned = 0;                                     // how far the mountains have moved
    double last = 0;
    uint32_t noise = 1;

    static int stageAt(double s) { return s < 0 ? 1 : (int)(s / racer::kStage) + 1; }
    static int sceneAt(double s) { return (stageAt(s) - 1) % kScenes; }
    static uint32_t dice(uint32_t v) { v *= 2654435761u; v ^= v >> 15; v *= 2246822519u; v ^= v >> 13; v *= 3266489917u; return v ^ v >> 16; }

    static float bendAt(double s)                         // softened, so that a bend begins gently
    {
        float b = 0;
        for (int i = -2; i <= 2; ++i) { const double a = s + i * 11.0; if (a > 0) b += racer::Game::roadBend(a, stageAt(a)); }
        return b * 0.2f;
    }
    static float heightAt(double s)
    {
        const double st = s / racer::kStage;
        const int n = s < 0 ? 0 : (int)st;
        const float t = (float)(st - n);
        float a = kLook[n % kScenes].hill;
        if (t > 0.94f) a += (kLook[(n + 1) % kScenes].hill - a) * soft((t - 0.94f) / 0.06f);
        if (s < 120) a *= soft((float)s / 120);           // the start is level
        return a * (5.0f * std::sin((float)std::fmod(s / 60.0, 6.283185307)) + 3.0f * std::sin((float)std::fmod(s / 37.0, 6.283185307)));
    }

    void span(int y, float a, float b, uint32_t c)
    {
        int i = (int)(a + 0.5f), j = (int)(b + 0.5f);
        if (i < 0) i = 0;
        if (j > W) j = W;
        for (uint32_t* p = px + y * W + i, *e = px + y * W + j; p < e; ++p) *p = c;
    }

    // foot = lower edge, clip = first line hidden by the road in front; lamp = 1: brake lights
    void sprite(int id, float x, float foot, float width, int clip, uint32_t haze, int fog, bool lamp = false)
    {
        if (width < 1.2f || width > 1600.0f || x + width * 0.5f < 0 || x - width * 0.5f > W) return;
        const Sprite* s = &kSprites[kFirst[id]];
        for (int n = kFirst[id + 1] - kFirst[id]; n > 1 && s[1].w >= width; --n) ++s;   // the smaller version is enough
        const float hgt = width * s->h / s->w, x0 = x - width * 0.5f, y0 = foot - hgt;
        int a = (int)std::ceil(x0 - 0.5f), b = (int)std::ceil(x0 + width - 0.5f), t = (int)std::ceil(y0 - 0.5f), u = (int)std::ceil(foot - 0.5f);
        if (a < 0) a = 0;
        if (b > W) b = W;
        if (t < 0) t = 0;
        if (u > clip) u = clip;
        if (a >= b || t >= u) return;
        uint32_t mist[64];
        const uint32_t* pal = kPal[s->pal];
        if (fog || lamp)
        {
            for (int i = 2; i < 64; ++i)
            {
                uint32_t c = pal[i];
                if (lamp && (c >> 16) > 0xB0 && (c >> 8 & 255) < 0x40 && (c & 255) < 0x48) c = 0xFF6048;
                mist[i] = fog ? mix(c, haze, fog) : c;
            }
            pal = mist;
        }
        const int step = (int)(s->w * 65536.0f / width), u0 = (int)((a + 0.5f - x0) * step), down = (int)(s->h * 65536.0f / hgt);
        int v0 = (int)((t + 0.5f - y0) * down);
        for (int y = t; y < u; ++y, v0 += down)
        {
            const int v = v0 >> 16;
            const uint8_t* row = (const uint8_t*)kPixels + s->at + (v < s->h ? v : s->h - 1) * s->w;
            uint32_t* p = px + y * W + a;
            int q = u0;
            for (int i = a; i < b; ++i, ++p, q += step)
            {
                const int k = q >> 16;
                if (k >= s->w) break;
                const uint8_t c = row[k];
                if (c > 1) *p = pal[c];
                else if (c) *p = mix(*p, 0x181020, 104);
            }
        }
    }

    void backdrop(double s, float pitch)
    {
        const int now = sceneAt(s);
        const double left = racer::kStage - std::fmod(s < 0 ? 0 : s, (double)racer::kStage);
        const int next = (now + 1) % kScenes, f = left < 240 ? (int)(256 * soft((float)(240 - left) / 240)) : 0;
        const int hor = (int)(kHor + pitch + 0.5f);
        for (int y = 0; y < H; ++y)
        {
            int v = y - hor + kSkyH;                      // the lower edge of the sky picture lies on the horizon
            uint32_t* p = px + y * W;
            if (v >= kSkyH) { const uint32_t c = mix(mix(kLook[now].ground[0], kLook[now].haze, 200), mix(kLook[next].ground[0], kLook[next].haze, 200), f); for (int x = 0; x < W; ++x) p[x] = c; continue; }
            if (v < 0) v = 0;
            const uint8_t* a = (const uint8_t*)kSky[now] + v * W; const uint32_t *pa = kSkyPal[now], *pb = kSkyPal[next];
            if (!f) for (int x = 0; x < W; ++x) p[x] = pa[a[x]];
            else { const uint8_t* b = (const uint8_t*)kSky[next] + v * W; for (int x = 0; x < W; ++x) p[x] = mix(pa[a[x]], pb[b[x]], f); }
        }
        for (int layer = 0; layer < 2; ++layer)           // two rows of mountains, the far one moves less
        {
            const uint32_t c = layer ? mix(kLook[now].front, kLook[next].front, f) : mix(kLook[now].back, kLook[next].back, f);
            const uint32_t white = layer ? 0 : mix(kLook[now].snow, kLook[next].snow, f);
            const float move = turned * (layer ? 1.0f : 0.5f) + layer * 131;
            for (int x = 0; x < W; ++x)
            {
                const int k = (int)std::floor(x + move) & 1023;
                const float tall = (kRidge[now][layer][k] * (256 - f) + kRidge[next][layer][k] * f) / 256.0f;
                int top = hor - (int)tall;
                const int cap = top + (int)(tall * 0.28f) + (k >> 1 & 1) * 2 + (k >> 2 & 1);
                for (int y = top < 0 ? 0 : top; y < hor && y < H; ++y) px[y * W + x] = kLook[now].snow && !layer && y < cap && tall > 16 ? white : c;
                if (kLook[now].kind == City && f < 200)       // lit windows
                    for (int y = top + 2; y < hor - 1 && y < H; y += 3)
                        if (y >= 0 && k % 3 && (dice((uint32_t)(k / 3 * 71 + (hor - y) / 3 * 977 + layer * 5)) & 7) < 2) px[y * W + x] = mix(layer ? 0xFFD884 : 0xC088D0, c, f);
            }
        }
    }

    // What stands beside the road at piece n. row 0: next to the road, row 1: further out.
    // The road is cut into sections of about 170 m with a character of their own: avenue, bushes, forest, open.
    static int standing(long n, int side, int row, float& at)
    {
        const double s = (double)n * kLen;
        const int scene = sceneAt(s);
        const Look& l = kLook[scene];
        const uint32_t r = dice((uint32_t)n * 4 + (side > 0) * 2 + row), part = dice((uint32_t)(n / 48) * 2 + 77 + (side > 0 && (n / 48) % 3 == 0));
        const int type = part % 5;
        const bool wet = l.side == side;
        const auto pick = [&](const int* list, int count) { return list[(r >> 8) % (uint32_t)count]; };
        static const int kNearTree[8][6] = {
            { kPalm0, kPalm1, kPalm2, kPalm0, kPalm1, kPalm2 }, { kTree0, kTree1, kTree2, kTree4, kTree0, kTree9 }, { kCactus0, kCactus1, kCactus0, kRock0, kCactus1, kTree10 },
            { kPalm0, kPalm1, kPalm2, kPalm0, kPalm1, kPalm2 }, { kTree2, kTree2, kTree4, kTree1, kTree9, kTree2 }, { kTree5, kTree6, kTree7, kTree8, kTree5, kTree6 },
            { kFir0, kFir1, kFir0, kFir1, kFir2, kFir0 }, { kPalm0, kTree11, kPalm1, kTree3, kPalm2, kTree11 } };
        static const int kFarTree[8][4] = { { kPalm1, kPalm2, kTree3, kPalm0 }, { kTree0, kTree1, kTree4, kTree3 }, { kRock0, kCactus0, kRock0, kTree10 }, { kTower0, kTower1, kTower2, kTower0 },
            { kTree1, kTree4, kTree2, kTree0 }, { kTree7, kTree5, kFir2, kTree8 }, { kFir0, kFir1, kFir0, kFir2 }, { kTree11, kTree3, kPalm0, kTree0 } };
        static const int kLow[8][5] = { { kGrass1, kBush0, kGrass1, kBush2, kGrass0 }, { kBush0, kBush1, kGrass2, kBush2, kGrass0 }, { kBush3, kRock0, kGrass3, kGrass1, kBush3 }, { kBush0, kBush2, kBush0, kBush2, kBush0 },
            { kGrass2, kBush1, kGrass0, kBush2, kGrass2 }, { kBush4, kBush5, kGrass3, kBush4, kRock2 }, { kBush6, kRock1, kBush6, kBush6, kRock1 }, { kFern, kBush7, kFern, kBush0, kRock2 } };
        static const int kExtra[8][4] = { { kShade0, kShade1, kHut, kSurf }, { kHay, kFarm, kMill, kHay }, { kRock0, kRock0, kFarm, kCactus1 }, { kTower2, kTower1, kTower0, kTower2 },
            { kOldMill, kCottage, kMill, kOldMill }, { kCottage, kHay, kFarm, kRock2 }, { kSnowman, kCabin, kSnowman, kCabin }, { kTemple, kHut, kRock2, kTemple } };

        if (!row)
        {
            const float b = bendAt(s);
            if (std::fabs(b) > 0.42f && n % 5 == 0 && (b > 0) == (side < 0)) { at = 8.4f; return b > 0 ? kArrowR : kArrowL; }
            if (n % 61 == (side < 0 ? 9 : 39) && std::fabs(b) < 0.42f) { at = wet ? 9.6f : 11.0f; return kBoard0 + (int)((uint32_t)(n / 61 * 2 + (side > 0)) * 7u + 3u) % 10; }
            if (l.kind == City && n % 8 == 0) { at = 7.6f; return side < 0 ? kLampR : kLampL; }
            const bool tree = type == 0 ? n % 4 == 0 : type == 1 ? n % 7 == 0 : type == 2 ? false : type == 3 ? n % 3 == 0 && (r & 3) : n % 5 == 0 && (r & 1);
            if (tree) { at = 9.8f + (r >> 4 & 7) * 0.16f; return l.kind == City && (r & 1) ? pick(kLow[scene], 5) : pick(kNearTree[scene], 6); }
            if ((r & 15) < (type == 2 ? 7u : 4u)) { at = 8.0f + (r >> 4 & 15) * 0.17f; return pick(kLow[scene], 5); }
            return -1;
        }
        if (wet) return -1;
        if (n % 23 == (long)(part >> 8) % 23) { const int id = pick(kExtra[scene], 4); at = 15.5f + (r >> 4 & 7) + kMetres[id] * 0.3f; return id; }
        if (l.kind == City) { if (n % 5) return -1; at = 23.0f + (r >> 4 & 7); return pick(kFarTree[scene], 4); }
        const uint32_t dense = type == 3 ? 9 : type == 2 ? 2 : l.kind == Field ? 1 : scene == 2 ? 2 : 4;
        if ((r & 15) < dense) { at = 14.5f + (r >> 4 & 31) * 0.8f; return pick(kFarTree[scene], 4); }
        if ((r & 15) == 15) { at = 13.0f + (r >> 4 & 15); return pick(kLow[scene], 5); }
        return -1;
    }

    // lean -1 .. 1: how far the car turns in
    void draw(const racer::Game& g, float own, float lean, double time)
    {
        const double me = g.distance, eye = me - kOwn;
        const float slope = (heightAt(me + 6) - heightAt(me - 6)) / 12.0f;
        const float pitch = limit(slope * kD * 0.22f, -14, 14);
        const float camY = heightAt(me) + kEye, camX = 0.35f * own * kHalfRoad;
        turned += (float)(me - last) * bendAt(me) * 0.55f;
        last = me;
        if (std::fabs(turned) > 100000) turned = 0;
        backdrop(me, pitch);

        struct Point { float x, y, w, z; int clip; float dir; } p[kPieces + 1];
        const long base = (long)std::floor(eye / kLen);
        float x = 0, dx = 0;
        int clip = H;
        for (int i = 0; i <= kPieces; ++i)
        {
            const double s = (base + i) * (double)kLen;
            float z = (float)(s - eye);
            const float front = 1.6f;
            if (z < front) z = front;
            const float q = kD / z;
            p[i] = { kMid + (x - camX) * q, kHor + pitch + (camY - heightAt(s)) * q, kHalfRoad * q, z, clip, dx };
            dx += bendAt(s) * kSharp * kLen;
            x += dx * kLen;
            if (!i) continue;
            const Point &a = p[i - 1], &b = p[i];
            int y1 = (int)std::ceil(a.y - 0.5f), y0 = (int)std::ceil(b.y - 0.5f);
            if (y1 > clip) y1 = clip;
            if (y0 < 0) y0 = 0;
            if (y0 < y1)
            {
                const long n = base + i - 1;
                const Look& l = kLook[sceneAt(n * (double)kLen)];
                const int k = (int)(n & 1);
                const int fog = (int)(215 * limit((z - 50) / 270, 0, 1)), flat = (int)(256 * limit((z - 90) / 130, 0, 1));
                const auto tone = [&](const uint32_t* c) { return mix(mix(c[k], mix(c[0], c[1], 128), flat), l.haze, fog); };
                const uint32_t ground = tone(l.ground), kerb = tone(l.kerb), tar = tone(l.road), line = mix(0xFAF6F0, l.haze, fog);
                const uint32_t sea = mix(l.water, l.haze, fog / 2), foam = mix(0xFFFFFF, l.haze, fog / 2), wet = mix(mix(l.ground[1], 0x9A7848, 90), l.haze, fog);
                const float shore = 15.0f + 1.3f * std::sin(n * 0.31f) + 0.7f * std::sin((float)time * 1.3f + n * 0.2f);
                static const uint32_t kBed[6] = { 0xE8344C, 0xFFCC30, 0xF078B4, 0xFA7828, 0xF4F0F4, 0x9C48B8 };
                uint32_t bed[6];
                if (l.kind == Field) for (int e = 0; e < 6; ++e) bed[e] = mix(k ? kBed[e] : mix(kBed[e], 0x2C7038, 60), l.haze, fog);
                const uint32_t walk = mix(k ? 0x6C6890 : 0x625E86, l.haze, fog);
                const float r = 1.0f / (a.y - b.y);
                for (int y = y0; y < y1; ++y)
                {
                    const float t = (y + 0.5f - b.y) * r, c = b.x + (a.x - b.x) * t, w = b.w + (a.w - b.w) * t, m = w / kHalfRoad;
                    span(y, 0, c - w, ground);
                    span(y, c + w, W, ground);
                    if (l.kind == Field)                  // long beds of flowers beside the road
                        for (int e = 0; e < 12; ++e)
                        {
                            const float f0 = (13.0f + e * 3.6f) * m, f1 = f0 + 2.7f * m;
                            if (c - f0 < 0 && c + f0 > W) break;
                            span(y, c - f1, c - f0, bed[e % 6]);
                            if (l.side <= 0) span(y, c + f0, c + f1, bed[(e + 3) % 6]);
                        }
                    if (l.kind == City) { span(y, c - 10.5f * m, c + 10.5f * m, walk); span(y, c - w * 1.16f, c + w * 1.16f, tar); }
                    if (l.water)
                    {
                        const float o = (float)l.side, e = c + o * shore * m;
                        const auto strip = [&](float from, float to, uint32_t col) { if (o < 0) span(y, to, from, col); else span(y, from, to, col); };
                        strip(e - o * 1.6f * m, e, wet);
                        strip(e, o < 0 ? 0 : (float)W, sea);
                        strip(e, e + o * 0.7f * m, foam);
                        if ((n + (long)(time * 2)) % 5 == 0) strip(e + o * 4.0f * m, e + o * 9.0f * m, mix(sea, 0xFFFFFF, 90));
                    }
                    span(y, c - w * 1.11f, c + w * 1.11f, kerb);
                    span(y, c - w, c + w, tar);
                    if (z < 260) { span(y, c - w * 0.965f, c - w * 0.94f, line); span(y, c + w * 0.94f, c + w * 0.965f, line); }
                    if (k && z < 200) { const float h = w * 0.014f; for (int q2 = -1; q2 <= 1; q2 += 2) { const float at = c + q2 * w / 3; span(y, at - h, at + h + 0.4f, line); } }
                }
                clip = y0;
            }
            p[i].clip = clip;
        }

        for (int i = kPieces; i > 0; --i)                 // from far to near
        {
            const Point& a = p[i];
            const long n = base + i;
            const double s = n * (double)kLen;
            const uint32_t haze = kLook[sceneAt(s)].haze;
            const int fog = (int)(215 * limit((a.z - 50) / 270, 0, 1)), see = p[i].clip;
            const float m = a.w / kHalfRoad;
            if (a.z > 2.2f)
            {
                const double gate = std::fmod(s, (double)racer::kStage);
                if (s > 0 && ((s < 20 && std::fabs(s - 17.5) < 0.1) || (s > 100 && gate < kLen)))
                    sprite(s < 20 ? kStart : kCheck, a.x, a.y, 2.5f * a.w, see, haze, fog);
                else for (int row = 1; row >= 0; --row) for (int side = -1; side <= 1; side += 2)
                {
                    float at = 0;
                    const int id = standing(n, side, row, at);
                    if (id >= 0) sprite(id, a.x + side * at * m, a.y, kMetres[id] * m, see, haze, fog);
                }
            }
            for (const racer::Car& c : g.car)             // the others
            {
                const float z = c.ahead + kOwn;
                if (!c.on || z >= a.z || z < p[i - 1].z || z < 3) continue;
                const Point& b = p[i - 1];
                const float t = (1 / z - 1 / a.z) / (1 / b.z - 1 / a.z), cx = a.x + (b.x - a.x) * t, cy = a.y + (b.y - a.y) * t, cw = kHalfRoad * kD / z;
                const float ox = cx + c.x * cw, turn = (a.dir - (ox - kMid) / kD) / 0.157f;
                static const int kKind[5] = { kTaxi0, kCoupe0, kVan0, kTruck0, kWagon0 };
                const int id = kKind[c.colour] + 2 + (int)std::floor(limit(turn, -2, 2) + 0.5f);
                sprite(id, ox, cy + 0.10f * cw / kHalfRoad, kMetres[id] * cw / kHalfRoad, p[i - 1].clip, haze, fog);
            }
            if (kOwn < a.z && kOwn >= p[i - 1].z)         // your car
            {
                const float v = g.speed / racer::kTop, q = kD / kOwn;
                noise = noise * 1103515245u + 12345u;
                const float shake = g.onSand() && g.speed > 3 ? (noise >> 20 & 3) - 1.0f : (v > 0.1f && (noise >> 22 & 7) == 0 ? 1.0f : 0.0f);
                const float ox = kMid + (own * kHalfRoad - camX) * q, oy = kHor + pitch + kEye * q + 3 + shake;
                const float hard = std::fabs(lean) * v;
                if (g.speed > 3 && (g.onSand() || hard > 0.62f))   // dust beside the road, smoke in fast bends
                {
                    const int kind = kDust0 + (g.onSand() ? kLook[sceneAt(me)].dust : 3);
                    for (int k = 0; k < 8; ++k)
                    {
                        noise = noise * 1103515245u + 12345u;
                        sprite(kind, ox + (k & 1 ? 35 : -35) - lean * 14 + (float)(noise >> 16 & 15) - 8, oy + 2 - (float)(noise >> 20 & 15), 7.0f + (noise >> 25 & 15), H, 0, 0);
                    }
                }
                const int step = 4 + (int)std::floor(limit(lean, -1, 1) * 4 + 0.5f), beat = g.speed > 1 && (int)(time * (4 + 9 * v)) & 1;
                sprite(kOwn0_0 + step * 2 + beat, ox + lean * 3, oy, kMetres[kOwn0_0] * q, H, 0, 0, g.brake > 0.1f);
            }
        }
    }
};

} // namespace road
