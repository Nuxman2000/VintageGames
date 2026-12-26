// cars.cpp - small 3D models of the cars, seen from behind, turned step by step: cars OUTDIR
// Own designs, no real makes. Writes raw RGBA pictures; sprites2.py makes pixel pictures from them.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

struct V { float x, y, z; };
static V operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
static V operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static V operator*(V a, float f) { return { a.x * f, a.y * f, a.z * f }; }
static V operator*(V a, V b) { return { a.x * b.x, a.y * b.y, a.z * b.z }; }
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float len(V a) { return std::sqrt(dot(a, a)); }
static V unit(V a) { return a * (1 / len(a)); }
static float cl(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static V mixv(V a, V b, float t) { return a * (1 - t) + b * t; }
static V hex(uint32_t c) { auto f = [](uint32_t v) { return std::pow((v & 255) / 255.0f, 2.2f); }; return { f(c >> 16), f(c >> 8), f(c) }; }

struct P2 { float z, y; };
typedef std::vector<P2> Poly;
static float poly(const Poly& v, float z, float y)
{
    float d = 1e9f, s = 1;
    for (size_t i = 0, j = v.size() - 1; i < v.size(); j = i++)
    {
        const float ex = v[j].z - v[i].z, ey = v[j].y - v[i].y, wx = z - v[i].z, wy = y - v[i].y;
        const float t = cl((wx * ex + wy * ey) / (ex * ex + ey * ey), 0, 1), bx = wx - ex * t, by = wy - ey * t;
        d = std::min(d, bx * bx + by * by);
        const bool a = y >= v[i].y, b = y < v[j].y, c = ex * wy > ey * wx;
        if ((a && b && c) || (!a && !b && !c)) s = -s;
    }
    return s * std::sqrt(d);
}
static float box(V p, V c, V h, float r)
{
    const V q = { std::fabs(p.x - c.x) - h.x + r, std::fabs(p.y - c.y) - h.y + r, std::fabs(p.z - c.z) - h.z + r };
    return len({ std::max(q.x, 0.f), std::max(q.y, 0.f), std::max(q.z, 0.f) }) + std::min(std::max(q.x, std::max(q.y, q.z)), 0.f) - r;
}
static float both(float a, float b, float r)              // two walls, rounded where they meet
{
    const float x = std::max(a + r, 0.f), y = std::max(b + r, 0.f);
    return std::min(std::max(a, b), -r) + std::sqrt(x * x + y * y);
}
static float ball(V p, V c, float r) { return len(p - c) - r; }
static float stick(V p, V a, V b, float r) { const V u = p - a, w = b - a; return len(u - w * cl(dot(u, w) / dot(w, w), 0, 1)) - r; }

enum Mat { Paint, Glass, Tyre, Rim, Black, Skin, HairA, HairB, ShirtA, ShirtB, Seat, Chrome, Cargo, Sign, Ground };
struct Model
{
    const char* name; int kind; uint32_t paint, second;
    Poly body, top; float wide, topWide, wheelR, zr, zf; float span;     // span = metres shown across the picture
};
static std::vector<Model> models()
{
    return {
        { "own", 0, 0xD81420, 0x701018, { { -2.2f, .30f }, { -2.25f, .58f }, { -2.2f, .84f }, { -2.05f, .93f }, { -1.0f, .92f }, { -.85f, .82f }, { .55f, .80f }, { 1.0f, .77f }, { 2.0f, .56f }, { 2.25f, .42f }, { 2.2f, .22f } }, {}, 1.0f, 0, .34f, -1.42f, 1.38f, 3.5f },
        { "taxi", 1, 0xF4B414, 0x202020, { { -2.15f, .30f }, { -2.22f, .60f }, { -2.18f, .90f }, { -2.05f, .98f }, { 1.0f, .94f }, { 2.0f, .78f }, { 2.18f, .55f }, { 2.1f, .25f } }, { { -1.8f, .92f }, { -1.3f, 1.42f }, { .15f, 1.44f }, { .95f, .92f } }, .93f, .74f, .33f, -1.35f, 1.4f, 3.3f },
        { "coupe", 2, 0x1C5CD8, 0xF0F0F0, { { -2.1f, .28f }, { -2.18f, .55f }, { -2.12f, .86f }, { -1.95f, .92f }, { .9f, .84f }, { 1.95f, .62f }, { 2.2f, .42f }, { 2.1f, .22f } }, { { -1.95f, .86f }, { -.75f, 1.24f }, { .0f, 1.25f }, { .9f, .82f } }, .95f, .70f, .34f, -1.35f, 1.35f, 3.3f },
        { "van", 3, 0x24B4AC, 0xF4EEDC, { { -2.1f, .32f }, { -2.18f, .60f }, { -2.14f, 1.02f }, { 1.95f, 1.02f }, { 2.12f, .8f }, { 2.1f, .3f } }, { { -2.12f, .98f }, { -1.98f, 1.88f }, { -1.8f, 1.95f }, { 1.2f, 1.95f }, { 1.45f, 1.85f }, { 1.98f, .98f } }, .92f, .82f, .33f, -1.3f, 1.3f, 3.4f },
        { "truck", 4, 0x2C68A8, 0x7C8C5C, { { 1.35f, .50f }, { 1.35f, 2.2f }, { 2.3f, 2.2f }, { 2.7f, 1.35f }, { 2.8f, .5f } }, { { -2.9f, .92f }, { -2.9f, 2.75f }, { -2.75f, 2.85f }, { 1.1f, 2.85f }, { 1.2f, .92f } }, 1.08f, 1.16f, .46f, -1.9f, 1.95f, 4.6f },
        { "wagon", 5, 0xE8ECF2, 0x9C1C2C, { { -2.2f, .30f }, { -2.26f, .60f }, { -2.2f, .95f }, { 1.0f, .93f }, { 2.0f, .78f }, { 2.2f, .55f }, { 2.1f, .25f } }, { { -2.15f, .92f }, { -1.85f, 1.42f }, { .15f, 1.45f }, { .95f, .92f } }, .93f, .76f, .33f, -1.35f, 1.4f, 3.3f },
    };
}

struct Scene
{
    Model m; float yaw, roll; int beat;                    // beat: second picture for wheels and hair
    V local(V p, bool sprung) const
    {
        const float c = std::cos(yaw), s = std::sin(yaw);
        V q = { p.x * c - p.z * s, p.y, p.x * s + p.z * c };
        if (sprung) { const float a = std::cos(roll), b = std::sin(roll), y = q.y - .35f; q = { q.x * a - y * b, q.x * b + y * a + .35f, q.z }; }
        return q;
    }
    float at(V w, int& mat) const
    {
        const V p = local(w, true), g = local(w, false);
        float d = 1e9f; mat = Paint;
        const auto add = [&](float e, int n) { if (e < d) { d = e; mat = n; } };
        const float side = std::fabs(p.x);
        float shell = both(poly(m.body, p.z, p.y), side - (m.wide - .16f * cl((p.y - .55f) * 1.6f, 0, 1) - .05f * cl((.45f - p.y) * 3, 0, 1)), .06f);
        if (m.kind == 0) shell = std::max(shell, -box(p, { 0, .95f, -.22f }, { .74f, .42f, .66f }, .08f));      // open
        for (float z : { m.zr, m.zf }) shell = std::max(shell, -std::max(std::hypot(g.z - z, g.y - m.wheelR) - m.wheelR - .05f, .55f - std::fabs(g.x)));
        add(shell, Paint);
        if (!m.top.empty())
        {
            const float lo = m.top[0].y, hi = m.kind == 4 ? 2.85f : 1.45f;
            const float tw = m.kind == 4 ? m.topWide : m.wide - .1f + (m.topWide - m.wide + .1f) * cl((p.y - lo) / (hi - lo), 0, 1);
            add(both(poly(m.top, p.z, p.y), side - tw, .05f), m.kind == 4 ? Cargo : Glass);
        }
        for (float z : { m.zr, m.zf })
        {
            const float r = std::hypot(g.z - z, g.y - m.wheelR), x = std::fabs(g.x), out = m.wide - .03f, wd = m.kind == 0 && z < 0 ? .17f : .13f;
            add(both(r - m.wheelR, std::fabs(x - out + wd) - wd, .04f), r < m.wheelR * .62f ? Rim : Tyre);
        }
        if (m.kind == 0)
        {
            const float blow = beat ? .05f : -.02f;
            for (int k = -1; k <= 1; k += 2)
            {
                const float x = .37f * k;
                add(box(p, { x, .78f, -.72f }, { .24f, .30f, .07f }, .06f), Seat);
                add(box(p, { x, .86f, -.50f }, { .21f, .22f, .12f }, .09f), k < 0 ? ShirtA : ShirtB);
                add(ball(p, { x, 1.19f, -.46f }, .135f), Skin);
                add(stick(p, { x + .19f * k, .98f, -.45f }, { x + .22f * k, .84f, -.1f }, .055f), k < 0 ? ShirtA : ShirtB);
            }
            add(std::max(ball(p, { -.37f, 1.225f, -.49f }, .15f), 1.14f - p.y), HairA);
            add(ball(p, { .37f, 1.225f, -.49f }, .16f), HairB);
            add(stick(p, { .37f, 1.2f, -.56f }, { .37f + blow, .96f, -.68f }, .115f), HairB);
            add(stick(p, { .30f, 1.2f, -.58f }, { .27f + blow * 2, 1.0f, -.74f }, .07f), HairB);
            const float u = (p.y - .78f) / .42f, zz = .74f - .42f * u;                                          // windscreen
            const float pane = both(std::fabs(p.z - zz) * .7f - .018f, std::max(side - .76f + .1f * u, std::fabs(p.y - 1.0f) - .23f), .01f);
            add(pane, side > .69f - .1f * u || p.y > 1.18f ? Black : Glass);
            add(box(p, { 0, 1.02f, -2.06f }, { .9f, .028f, .15f }, .025f), Paint);                                // wing
            add(box(p, { .7f * (p.x > 0 ? 1 : -1), .96f, -2.06f }, { .03f, .07f, .1f }, .01f), Paint);
            for (int k = -1; k <= 1; k += 2) add(box(p, { 1.0f * k, .93f, .5f }, { .11f, .06f, .05f }, .04f), Paint);
        }
        else if (m.kind == 1) add(box(p, { 0, 1.52f, -.5f }, { .3f, .09f, .08f }, .03f), Sign);
        else if (m.kind == 2) add(box(p, { 0, 1.0f, -2.02f }, { .84f, .025f, .12f }, .02f), Paint);
        else if (m.kind == 3)
        {
            add(box(p, { -.32f, 2.1f, -.2f }, { .23f, .035f, 1.5f }, .03f), Sign);                                // a board on the roof
            add(box(p, { 0, 2.02f, -.9f }, { .7f, .03f, .03f }, .01f), Black); add(box(p, { 0, 2.02f, .6f }, { .7f, .03f, .03f }, .01f), Black);
        }
        else if (m.kind == 4) { add(box(p, { 0, .72f, -.2f }, { .55f, .14f, 2.7f }, .02f), Black); add(box(p, { 0, .55f, -2.85f }, { 1.05f, .09f, .05f }, .02f), Paint); add(box(p, { .85f * (p.x > 0 ? 1 : -1), .42f, -2.45f }, { .22f, .2f, .02f }, .01f), Black); }
        else if (m.kind == 5) { for (int k = -1; k <= 1; k += 2) add(box(p, { .6f * k, 1.5f, -.8f }, { .025f, .03f, .9f }, .02f), Black); add(box(p, { 0, 1.62f, -.8f }, { .5f, .12f, .55f }, .06f), Sign); }
        return d;
    }
};

static const char* glyph(char c)
{
    switch (c)
    {
        case 'B': return "1111010001111101000111110"; case 'E': return "1111110000111101000011111"; case 'A': return "0111010001111111000110001";
        case 'T': return "1111100100001000010000100"; case 'S': return "0111110000011100000111110"; case 'X': return "1000101010001000101010001"; case 'I': return "0111000100001000010001110";
    }
    return "0000000000000000000000000";
}
static bool text(const char* t, float x, float y, float w, float h)   // x, y from the middle; true = ink
{
    const int n = (int)std::char_traits<char>::length(t);
    const float u = (x / w + .5f) * (n * 6 - 1), v = (.5f - y / h) * 5;
    if (u < 0 || v < 0 || v >= 5) return false;
    const int k = (int)u / 6, i = (int)u % 6;
    return k < n && i < 5 && glyph(t[k])[(int)v * 5 + i] == '1';
}

// colour of a point; glow > 0 means that it shines by itself
static V colour(const Scene& s, V p, V n, int mat, float& gloss, float& glow)
{
    const Model& m = s.m; const float a = std::fabs(p.x);
    const V paint = hex(m.paint), second = hex(m.second), black = hex(0x18161E), red = hex(0xC01020), amber = hex(0xF08020), plate = hex(0xF4E8A8);
    gloss = 0; glow = 0;
    const bool back = n.z < -.6f;
    switch (mat)
    {
    case Tyre: return hex(0x1C1A20);
    case Rim: { const V q = s.local(p, false); (void)q; gloss = .3f; const float an = std::atan2(p.y - m.wheelR, p.z - (p.z < 0 ? m.zr : m.zf)) + (s.beat ? .6f : 0); return std::fmod(an + 7, 1.2566f) < .55f ? hex(0x505060) : hex(0xC8C8D4); }
    case Black: return black;
    case Skin: return hex(0xE8A880);
    case HairA: return hex(0x5A3018);
    case HairB: return hex(0xF0C040);
    case ShirtA: return hex(0xF4F4F4);
    case ShirtB: return hex(0x30B0D8);
    case Seat: return hex(0xB88858);
    case Chrome: gloss = .5f; return hex(0xA0A0B0);
    case Sign:
        if (m.kind == 1) { glow = .5f; return back && text("TAXI", p.x, p.y - 1.52f, .5f, .12f) ? black : hex(0xFFF4C0); }
        if (m.kind == 3) { gloss = .2f; return std::fabs(p.x + .32f) < .05f ? hex(0xE03040) : hex(0xFFE060); }
        gloss = .3f; return hex(0x303848);
    case Cargo:
        if (p.z < -2.8f && back)
        {
            if (text("BEATS", p.x, p.y - 1.95f, 1.6f, .42f)) return hex(0xF4ECC8);
            if (a < .02f || std::fabs(a - 1.05f) < .03f) return second * .45f;
            if (std::fabs(p.y - 1.25f) < .02f) return second * .5f;
        }
        else if (std::fmod(p.z + 9, .8f) < .07f) return second * .6f;                                              // ribs of the cover
        if (p.y < 1.08f) return hex(0x4C5038);
        return second * (.85f + .15f * std::sin(p.x * 9 + p.y * 3));
    case Glass:
        gloss = .55f;
        if (m.kind == 0) return hex(0x88B8D0);
        {
            const float lo = m.top[0].y, hi = m.kind == 3 ? 1.92f : 1.42f, u = (p.y - lo) / (hi - lo);
            const bool roof = (n.y > .85f && m.kind != 2) || u > (m.kind == 3 ? .78f : .9f);
            const bool post = back || n.z < -.3f ? a > (m.kind == 3 ? .62f : .64f - .05f * u) : std::fabs(n.x) > .5f && (std::fabs(p.z + .45f) < .05f || p.z < m.top[0].z + (m.kind == 3 ? .3f : .35f) + u * .3f || std::fabs(p.z - .35f) < .03f);
            if (roof || post || u < .06f || (m.kind == 3 && u < .16f)) { gloss = .3f; return m.kind == 3 ? second : m.kind == 2 ? paint : m.kind == 5 && roof ? paint : paint; }
            return mixv(hex(0x28384C), hex(0x7C9CB4), cl(u, 0, 1));
        }
    default: break;
    }
    gloss = .34f;
    const float y = p.y;
    if (m.kind == 0 && p.z < -2.0f && back)
    {
        if (y > .55f && y < .80f && a < .90f)
        {
            if (a < .25f && y > .575f && y < .765f) { gloss = 0; const bool ink = text("BEAT", p.x, y - .67f, .4f, .1f); return ink ? black : plate; }
            if (a > .32f && a < .86f && y > .59f && y < .765f)
            {
                gloss = .15f;
                if (std::fabs(y - .678f) < .012f) return black;
                if (a < .43f) { glow = .25f; return amber; }
                if (a < .455f) return black;
                glow = .3f; return red;
            }
            return black;
        }
        if (y < .43f) { for (float e : { .36f, .52f }) { const float r = std::hypot(a - e, y - .35f); if (r < .035f) return hex(0x050507); if (r < .065f) { gloss = .5f; return hex(0xB8B8C4); } } return black; }
        if (std::fabs(y - .5f) < .012f) return second;
    }
    else if (m.kind == 0)
    {
        if (n.y > .7f && p.z < -1.0f && p.z > -1.85f && a < .55f && std::fmod(p.z + 9, .16f) < .06f) return black;     // slots of the engine cover
        if (std::fabs(n.x) > .6f && y < .62f && y > .42f && p.z > -.9f && p.z < .5f && std::fmod(y * 1.0f, .07f) < .03f) return second * .6f;
        if (std::fabs(n.x) > .6f && y < .33f) return black;
    }
    else if (m.kind == 4)
    {
        if (back && p.z < -2.7f) { if (a > .72f) { glow = .3f; return a > .9f ? red : amber; } if (a < .25f) return plate; return black; }
        if (y > 1.4f && y < 2.05f && p.z > 1.5f) { gloss = .5f; return hex(0x405468); }
    }
    else if (p.z < -1.9f && back)
    {
        if (y < .46f) return black;
        const float top = m.kind == 3 ? .82f : .84f;
        if (y > .58f && y < top)
        {
            const bool lamp = m.kind == 2 ? std::hypot(a - .74f, y - .71f) < .1f || std::hypot(a - .48f, y - .71f) < .1f : m.kind == 3 ? a > .68f && a < .84f : a > .54f && a < .86f;
            if (lamp) { glow = .3f; return m.kind != 2 && y > (m.kind == 3 ? .74f : .77f) ? amber : red; }
            if (a < .24f && y < .74f) return text(m.kind == 1 ? "TAXI" : "BEAT", p.x, y - .66f, .38f, .09f) ? black : plate;
            if (m.kind == 5 || m.kind == 1) return a < .52f ? paint * .55f : paint;
        }
        if (std::fabs(y - .5f) < .015f) return paint * .35f;
        if (m.kind == 3 && y > .9f) return second;
    }
    else
    {
        if (y < .34f) return black;
        if (std::fabs(n.x) > .6f)
        {
            if (std::fabs(p.z + .42f) < .012f || std::fabs(p.z - .72f) < .012f) return paint * .4f;
            if (m.kind == 5 && y > .58f && y < .74f) return second;
            if (m.kind == 1 && y > .66f && y < .78f) return ((int)((p.z + 9) / .12f) + (int)(y / .06f)) & 1 ? black : hex(0xF8F8F8);
            if (m.kind == 3 && y > .9f) return second;
        }
        if (m.kind == 2 && n.y > .6f && a > .12f && a < .3f) return second;
    }
    return paint;
}

static V sky(V d) { return d.y > 0 ? mixv(hex(0xF4E8DC), hex(0x5C9CE8), std::pow(cl(d.y, 0, 1), .5f)) : mixv(hex(0x4C4850), hex(0x6C6470), cl(-d.y * 2, 0, 1)); }

static void render(const Scene& s, int w, int h, std::vector<uint8_t>& out)
{
    out.assign((size_t)w * h * 4, 0);
    const float up = 7.5f * 3.14159f / 180, far = 17.0f, scale = s.m.span / w;
    const V fwd = { 0, -std::sin(up), std::cos(up) }, high = { 0, std::cos(up), std::sin(up) }, eye = V{ 0, 0, -2.2f } - fwd * far;
    const V sun = unit({ .55f, .9f, -.75f });
    for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i)
    {
        const V aim = V{ 0, 0, -2.2f } + V{ 1, 0, 0 } * ((i + .5f - w * .5f) * scale) + high * ((h - j - .5f) * scale - .16f);
        const V d = unit(aim - eye);
        float t = far - 6; int mat = Ground; bool hit = false; V p{};
        for (int k = 0; k < 140 && t < far + 9; ++k)
        {
            p = eye + d * t; const float e = s.at(p, mat);
            if (e < .002f) { hit = true; break; }
            t += e * .8f;
        }
        const float floor = -eye.y / d.y;
        uint8_t* o = &out[((size_t)j * w + i) * 4];
        if (!hit || t > floor)
        {
            const V q = eye + d * floor; const V g = s.local(q, false);
            const float zl = s.m.kind == 4 ? 2.9f : 2.2f;
            if (floor > 0 && std::fabs(g.x) < s.m.wide + .12f && std::fabs(g.z) < zl + .1f) o[3] = 110;
            continue;
        }
        const float e = .003f; int q; const float c = s.at(p, q);
        const V n = unit({ s.at(p + V{ e, 0, 0 }, q) - c, s.at(p + V{ 0, e, 0 }, q) - c, s.at(p + V{ 0, 0, e }, q) - c });
        float gloss, glow; const V lp = s.local(p, true), ln = s.local(n, false);
        const V base = colour(s, lp, ln, mat, gloss, glow);
        float open = 0; for (int k = 1; k <= 4; ++k) open += (k * .09f - s.at(p + n * (k * .09f), q)) / (1 << k) * 4;
        const float ao = cl(1 - open * .9f, .25f, 1);
        float light = 1, st = .05f; for (int k = 0; k < 30 && st < 3; ++k) { const float z = s.at(p + sun * st, q); light = std::min(light, 9 * z / st); if (z < .003f) { light = 0; break; } st += std::max(z, .03f); }
        const float diff = std::max(dot(n, sun), 0.f) * cl(light, 0, 1);
        const V r = d - n * (2 * dot(d, n));
        V col = base * (V{ .42f, .46f, .56f } * (ao * (.65f + .35f * n.y)) + V{ 1.25f, 1.15f, .95f } * diff) + base * glow;
        const float fres = gloss * (.25f + .75f * std::pow(1 - std::max(-dot(d, n), 0.f), 3.f));
        col = col * (1 - fres * .6f) + sky(r) * (fres * ao);
        if (gloss > 0) col = col + V{ 1, .95f, .85f } * (std::pow(std::max(dot(r, sun), 0.f), 40.f) * gloss * 2.2f * cl(light, 0, 1));
        const auto b = [](float v) { return (uint8_t)(255 * cl(std::pow(cl(v, 0, 1), 1 / 2.2f), 0, 1) + .5f); };
        o[0] = b(col.x); o[1] = b(col.y); o[2] = b(col.z); o[3] = 255;
    }
}

int main(int, char** a)
{
    struct Job { Scene s; std::string name; int w, h; };
    std::vector<Job> jobs;
    for (const Model& m : models())
    {
        const bool own = m.kind == 0; const int turns = own ? 4 : 2;
        const int w = (own ? 176 : m.kind == 4 ? 150 : 112) * 4, h = (int)(w * (m.kind == 4 ? .90f : m.kind == 3 ? .78f : own ? .56f : .64f)) / 4 * 4;
        for (int t = -turns; t <= turns; ++t) for (int b = 0; b < (own ? 2 : 1); ++b)
        {
            const float yaw = t * (own ? 5.5f : m.kind == 4 ? 6.0f : 9.0f) * 3.14159f / 180;
            jobs.push_back({ { m, yaw, own ? t * .017f : 0.0f, b }, std::string(m.name) + "_" + std::to_string(t + turns) + (own ? "_" + std::to_string(b) : ""), w, h });
        }
    }
    std::vector<std::thread> pool; const int cores = std::max(2, (int)std::thread::hardware_concurrency() - 2);
    for (int c = 0; c < cores; ++c) pool.emplace_back([&, c] {
        for (size_t i = (size_t)c; i < jobs.size(); i += (size_t)cores)
        {
            std::vector<uint8_t> o; render(jobs[i].s, jobs[i].w, jobs[i].h, o);
            FILE* f = std::fopen((std::string(a[1]) + "/" + jobs[i].name + "_" + std::to_string(jobs[i].w) + "x" + std::to_string(jobs[i].h) + ".rgba").c_str(), "wb");
            std::fwrite(o.data(), 1, o.size(), f); std::fclose(f);
        } });
    for (auto& t : pool) t.join();
    std::printf("%zu pictures\n", jobs.size());
}
