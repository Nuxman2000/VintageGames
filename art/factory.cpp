// factory.cpp - calculates the pictures of BEAT BELT: a small path tracer (light, shadows and reflections as in reality). Runs on the PC only.
// factory SCENE OUT.rgba x y w h scale samples      x y w h = part of the page in pixels; writes w*scale x h*scale RGBA bytes
//   hall0           the factory behind the belts;  lampsN = the same after N missed pads, 4 = the red lamp is dark
//   panel0          the metal plates around it, seen straight from the front;  start0 = the same with a green key START
//   cardN           the same with N of 12 lamps of every instrument;  wheelCSS = with a gear of colour C (4 = grey) in step SS of 18
//   sign0           the sign for messages
//   padC, pileC     pad of colour C (0-3, 4 = joker, 5 = white) on the belt / on the sled, transparent around it
//   nextC           the same in the window NEXT;  sled = the sled;  gearsN = the gears, step N of 24
// Eye at 0, x to the right, y DOWN, z into the picture; 1 = the width of a belt. The camera fits to at() in belt_skin.py:
// px = 562 + 900 x / z, py = 200 + 900 y / z; the belts lie in the plane y = 7.533 - 0.4833 z, from z = 12 to 25.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

struct V { float x = 0, y = 0, z = 0; };
static V operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
static V operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static V operator*(V a, float f) { return { a.x * f, a.y * f, a.z * f }; }
static V operator*(V a, V b) { return { a.x * b.x, a.y * b.y, a.z * b.z }; }
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V cross(V a, V b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static V norm(V a) { return a * (1.0f / std::sqrt(std::max(1e-20f, dot(a, a)))); }
static V mix(V a, V b, float t) { return a * (1 - t) + b * t; }
static float clamp01(float t) { return std::min(1.0f, std::max(0.0f, t)); }
static float smooth(float a, float b, float x) { const float t = clamp01((x - a) / (b - a)); return t * t * (3 - 2 * t); }
static V rgb(int r, int g, int b) { auto f = [](int c) { return std::pow((float)c / 255.0f, 2.2f); }; return { f(r), f(g), f(b) }; }

struct Rnd { uint32_t s; float operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) / 16777216.0f; } };
static float hash(int x, int y, int z) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)z * 2147483647u; h = (h ^ (h >> 13)) * 1274126177u; return (float)((h ^ (h >> 16)) & 0xffffffu) / 16777216.0f; }
static float noise(V p)
{
    const float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
    const int x = (int)fx, y = (int)fy, z = (int)fz;
    float a = p.x - fx, b = p.y - fy, c = p.z - fz; a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b); c = c * c * (3 - 2 * c);
    float r = 0;
    for (int i = 0; i < 8; ++i) r += hash(x + (i & 1), y + (i >> 1 & 1), z + (i >> 2)) * ((i & 1) ? a : 1 - a) * ((i & 2) ? b : 1 - b) * ((i & 4) ? c : 1 - c);
    return r;
}
static float fbm(V p) { return 0.5f * noise(p) + 0.27f * noise(p * 2.1f) + 0.15f * noise(p * 4.3f) + 0.08f * noise(p * 8.7f); }

// ---------------------------------------------------------------------------------------------------------------- shapes and materials
enum Mat { BRICK, CONCRETE, PAINT, STEEL, HAZARD, RUBBER, DARK, COPPER, WOOD, PLASTIC, JOKER, GLASS, WORN, BRASS, LIGHT, ENAMEL, SHEET, LCD };
struct Shape                                    // a plate with round corners R and round edges r; with R = half the width it is a cylinder
{
    V at, ax, ay, az;                           // middle, three directions
    V half; float R = 0, r = 0; int mat = 0; V colour; float glow = 0;
    V lo, hi;                                   // box around it
    float sdf(V p) const
    {
        const float qx = std::fabs(p.x) - half.x + R, qy = std::fabs(p.y) - half.y + R, ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
        const float d = std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - R + r, e = std::fabs(p.z) - half.z + r;
        const float dx = std::max(d, 0.0f), ex = std::max(e, 0.0f);
        return std::sqrt(dx * dx + ex * ex) + std::min(std::max(d, e), 0.0f) - r;
    }
    V local(V p) const { return { dot(p, ax), dot(p, ay), dot(p, az) }; }
};
static std::vector<Shape> shapes;
struct Rect { V at, u, v, n, light; float area; };         // lamps and windows
static std::vector<Rect> lamps;
static V sunDir, sunLight; static bool hall = false, flat = false; static float fill = 1.0f;

static Shape& add(V at, V half, int mat, V colour, float r = 0.02f, float R = 0, V ax = { 1, 0, 0 }, V ay = { 0, 1, 0 }, V az = { 0, 0, 1 })
{
    Shape s; s.at = at; s.half = half; s.mat = mat; s.colour = colour; s.r = std::min(r, std::min(half.z, std::min(half.x, half.y)) * 0.98f); s.R = std::max(R, s.r); s.ax = ax; s.ay = ay; s.az = az;
    const V e = { std::fabs(ax.x) * half.x + std::fabs(ay.x) * half.y + std::fabs(az.x) * half.z, std::fabs(ax.y) * half.x + std::fabs(ay.y) * half.y + std::fabs(az.y) * half.z, std::fabs(ax.z) * half.x + std::fabs(ay.z) * half.y + std::fabs(az.z) * half.z };
    s.lo = at - e - V{ .001f, .001f, .001f }; s.hi = at + e + V{ .001f, .001f, .001f };
    shapes.push_back(s); return shapes.back();
}
enum Axis { X, Y, ZZ };
static Shape& rod(V at, float radius, float half, Axis a, int mat, V colour, float r = 0.02f)
{
    if (a == X) return add(at, { radius, radius, half }, mat, colour, r, radius, { 0, 0, 1 }, { 0, 1, 0 }, { 1, 0, 0 });
    if (a == Y) return add(at, { radius, radius, half }, mat, colour, r, radius, { 1, 0, 0 }, { 0, 0, 1 }, { 0, 1, 0 });
    return add(at, { radius, radius, half }, mat, colour, r, radius);
}
static void lamp(V at, V u, V v, V light) { const V c = cross(u, v); lamps.push_back({ at, u, v, norm(c), light, 4 * std::sqrt(dot(c, c)) }); }

struct Node { V lo, hi; int a, b; };            // b < 0: shapes order[a .. a - b)
static std::vector<Node> nodes; static std::vector<int> order;
static int build(int from, int to)
{
    Node n; n.lo = { 1e9f, 1e9f, 1e9f }; n.hi = { -1e9f, -1e9f, -1e9f };
    for (int i = from; i < to; ++i) { const Shape& s = shapes[order[i]]; n.lo = { std::min(n.lo.x, s.lo.x), std::min(n.lo.y, s.lo.y), std::min(n.lo.z, s.lo.z) }; n.hi = { std::max(n.hi.x, s.hi.x), std::max(n.hi.y, s.hi.y), std::max(n.hi.z, s.hi.z) }; }
    const int me = (int)nodes.size(); nodes.push_back(n);
    if (to - from <= 2) { nodes[me].a = from; nodes[me].b = -(to - from); return me; }
    const V d = n.hi - n.lo; const int k = d.x > d.y ? (d.x > d.z ? 0 : 2) : (d.y > d.z ? 1 : 2);
    auto key = [&](int i) { const V& p = shapes[i].at; return k == 0 ? p.x : k == 1 ? p.y : p.z; };
    const int m = (from + to) / 2; std::nth_element(order.begin() + from, order.begin() + m, order.begin() + to, [&](int a, int b) { return key(a) < key(b); });
    const int a = build(from, m), b = build(m, to); nodes[me].a = a; nodes[me].b = b; return me;
}
static bool inBox(const V& lo, const V& hi, V o, V inv, float far, float& in, float& out)
{
    const float x0 = (lo.x - o.x) * inv.x, x1 = (hi.x - o.x) * inv.x, y0 = (lo.y - o.y) * inv.y, y1 = (hi.y - o.y) * inv.y, z0 = (lo.z - o.z) * inv.z, z1 = (hi.z - o.z) * inv.z;
    in = std::max(0.0f, std::max(std::min(x0, x1), std::max(std::min(y0, y1), std::min(z0, z1))));
    out = std::min(far, std::min(std::max(x0, x1), std::min(std::max(y0, y1), std::max(z0, z1))));
    return in <= out;
}
static int trace(V o, V d, float& far, bool any = false)
{
    if (nodes.empty()) return -1;
    auto safe = [](float v) { return 1.0f / (std::fabs(v) < 1e-9f ? 1e-9f : v); };
    const V inv = { safe(d.x), safe(d.y), safe(d.z) };
    int stack[64], n = 0, hit = -1; stack[n++] = 0; float in, out;
    while (n)
    {
        const Node& q = nodes[stack[--n]];
        if (!inBox(q.lo, q.hi, o, inv, far, in, out)) continue;
        if (q.b >= 0) { stack[n++] = q.a; stack[n++] = q.b; continue; }
        for (int i = q.a; i < q.a - q.b; ++i)
        {
            const Shape& s = shapes[order[i]];
            if (!inBox(s.lo, s.hi, o, inv, far, in, out)) continue;
            const V p = s.local(o - s.at), e = s.local(d);
            float t = in;
            for (int k = 0; k < 60 && t <= out; ++k)
            {
                const float dist = s.sdf(p + e * t);
                if (dist < 0.0004f) { if (t < far) { far = t; hit = order[i]; } break; }
                t += dist;
            }
            if (any && hit >= 0) return hit;
        }
    }
    return hit;
}

struct Look { V colour; float rough = 0.6f, metal = 0, coat = 0.04f; V glow; V n; };
static V shapeNormal(const Shape& s, V p)
{
    const float h = 0.0006f; const V a = { h, -h, -h }, b = { -h, -h, h }, c = { -h, h, -h }, d = { h, h, h };
    const V n = a * s.sdf(p + a) + b * s.sdf(p + b) + c * s.sdf(p + c) + d * s.sdf(p + d);
    return norm(s.ax * n.x + s.ay * n.y + s.az * n.z);
}
static void bump(Look& k, V p, float size, float amount)
{
    const float h = 0.15f; const float m = noise(p * size);
    k.n = norm(k.n + V{ noise(p * size + V{ h, 0, 0 }) - m, noise(p * size + V{ 0, h, 0 }) - m, noise(p * size + V{ 0, 0, h }) - m } * (-amount / h));
}
static void wear(Look& k, const Shape& s, V q, V w, float much)       // paint is off at the edges
{
    const V e = { s.half.x - std::fabs(q.x), s.half.y - std::fabs(q.y), s.half.z - std::fabs(q.z) };
    const float a = std::min(e.x, e.y), b = std::max(e.x, e.y), c = std::max(std::min(a, e.z), std::min(b, std::max(a, e.z)));
    const float edge = std::exp(-c * 28.0f), n = fbm(w * 9.0f), m = fbm(w * 3.0f + V{ 7, 3, 1 });
    const float off = smooth(0.70f, 0.76f, n * 0.8f + edge * 0.45f * much + (m - 0.5f) * 0.3f);
    k.colour = mix(k.colour * (0.82f + 0.36f * m), mix(rgb(120, 112, 104), rgb(110, 66, 40), smooth(0.4f, 0.6f, noise(w * 14.0f))), off);
    k.metal = off * 0.55f; k.rough = k.rough + (0.5f - k.rough) * off;
    k.colour = k.colour * (1.0f - 0.30f * smooth(0.5f, 0.75f, fbm(V{ w.x * 6, w.y * 1.2f, w.z * 6 })));      // dirt that ran down
}
static Look look(const Shape& s, V w, V n)
{
    Look k; k.colour = s.colour; k.n = n; const V q = s.local(w - s.at);
    switch (s.mat)
    {
    case BRICK:
    {
        const float u = std::fabs(n.x) > 0.7f ? w.z : w.x, bw = 0.62f, bh = 0.215f; const int row = (int)std::floor(w.y / bh); const float x = u + (row & 1 ? bw / 2 : 0); const int col = (int)std::floor(x / bw);
        const float fx = x - (float)col * bw, fy = w.y - (float)row * bh, rim = std::min(std::min(fx, bw - fx), std::min(fy, bh - fy)) + (noise(w * 22.0f) - 0.5f) * 0.012f, h = hash(row, col, 3);
        const float in = smooth(0.008f, 0.022f, rim);
        V c = mix(rgb(142, 78, 58), rgb(178, 112, 84), h); if (hash(row, col, 9) > 0.86f) c = rgb(104, 62, 52);
        c = c * (0.7f + 0.6f * fbm(w * 11.0f));
        k.colour = mix(rgb(148, 140, 128) * (0.7f + 0.5f * noise(w * 30.0f)), c, in) * (0.65f + 0.6f * fbm(w * 0.7f)); k.rough = 0.95f; k.coat = 0.02f;
        if (rim < 0.03f) { V g; if (std::min(fy, bh - fy) < std::min(fx, bw - fx)) g = { 0, fy < bh / 2 ? -1.0f : 1.0f, 0 }; else g = { fx < bw / 2 ? -1.0f : 1.0f, 0, 0 }; k.n = norm(n + g * 0.55f * (1 - rim / 0.03f)); }
        bump(k, w, 26, 0.05f); break;
    }
    case CONCRETE:
    {
        const float a = fbm(w * 1.3f), b = fbm(w * 6.0f), stain = smooth(0.56f, 0.70f, fbm(w * 0.8f + V{ 31, 0, 8 }));
        k.colour = rgb(150, 144, 134) * (0.55f + 0.55f * a + 0.35f * b); k.colour = mix(k.colour, k.colour * 0.45f, stain);
        const float jx = std::fabs(w.x / 3.0f + 0.5f - std::round(w.x / 3.0f + 0.5f)) * 3.0f, jz = std::fabs(w.z / 3.0f - std::round(w.z / 3.0f)) * 3.0f;
        if (std::min(jx, jz) < 0.025f) k.colour = k.colour * 0.35f;
        k.rough = 0.28f + 0.35f * b - 0.12f * stain; k.coat = 0.045f; bump(k, w, 7, 0.012f); break;
    }
    case PAINT: k.rough = 0.38f; k.coat = 0.05f; bump(k, w, 18, 0.008f); wear(k, s, q, w, 1.0f); break;
    case WORN:  k.rough = 0.42f; wear(k, s, q, w, 1.5f); break;
    case ENAMEL: k.rough = 0.30f; k.coat = 0.05f; k.colour = k.colour * (0.93f + 0.14f * fbm(w * 1.7f)); if (fbm(w * 7.0f) > 0.73f) k.colour = k.colour * 0.8f; bump(k, w, 5, 0.006f); break;
    case SHEET:
        k.rough = 0.42f; k.metal = 0.55f; k.colour = k.colour * (0.70f + 0.45f * fbm(w * 2.0f) + 0.16f * noise(V{ w.x * 3, w.y * 90, 1 }));
        k.colour = mix(k.colour, rgb(120, 72, 44), 0.55f * smooth(0.60f, 0.74f, fbm(w * 2.6f + V{ 5, 9, 0 }))); break;
    case STEEL: k.metal = 0.85f; k.rough = 0.30f + 0.25f * fbm(w * 5.0f); k.colour = k.colour * (0.75f + 0.5f * fbm(w * 9.0f)); break;
    case BRASS: k.metal = 0.95f; k.rough = 0.24f + 0.2f * fbm(w * 8.0f); k.colour = k.colour * (0.75f + 0.5f * fbm(w * 6.0f)); break;
    case COPPER: k.metal = 0.7f; k.rough = 0.38f; k.colour = mix(k.colour, rgb(88, 62, 46), smooth(0.4f, 0.65f, fbm(w * 5.0f))); break;
    case HAZARD:
    {
        const float a = (q.x + q.y) / 0.32f; const bool dark = a - std::floor(a) < 0.5f;
        k.colour = dark ? rgb(38, 36, 34) : rgb(238, 178, 30); k.rough = 0.42f; wear(k, s, q, w, 1.0f); break;
    }
    case RUBBER:
    {
        const float a = q.y / 0.26f, f = a - std::floor(a);
        k.colour = rgb(58, 58, 62) * (0.75f + 0.5f * fbm(w * 5.0f)); k.rough = 0.55f; k.coat = 0.04f;
        if (f < 0.22f) { k.colour = k.colour * (f < 0.11f ? 0.45f : 1.35f); k.n = norm(n + s.ay * (f < 0.11f ? 0.5f : -0.5f)); }
        break;
    }
    case WOOD: { const float g = noise(V{ q.x * 2.0f, q.y * 26.0f, q.z * 26.0f }); k.colour = mix(rgb(150, 108, 66), rgb(196, 152, 98), g) * (0.75f + 0.4f * fbm(w * 4.0f)); k.rough = 0.8f; k.coat = 0.03f; break; }
    case JOKER:
        k.rough = 0.32f;
        if (std::fabs(q.x) < s.half.x * 0.80f && std::fabs(q.z) < s.half.z * 0.55f && std::fabs(n.y) + std::fabs(n.z) > 0.5f)
        { static const V c[4] = { rgb(224, 48, 34), rgb(40, 116, 214), rgb(146, 80, 200), rgb(246, 186, 30) }; const float a = (q.x / (s.half.x * 0.80f) + 1) * 2; const int i = std::min(3, std::max(0, (int)a)); if (std::fabs(a - (float)i - 0.5f) < 0.42f) k.colour = c[i]; }
        break;
    case PLASTIC: k.rough = 0.34f; k.coat = 0.045f; bump(k, w, 60, 0.012f); break;
    case GLASS: k.rough = 0.05f; k.coat = 0.05f; break;
    case LCD: k.rough = 0.12f; k.colour = k.colour * (0.95f + 0.08f * fbm(w * 1.2f)); break;
    case DARK: k.rough = 0.7f; break;
    case LIGHT: k.rough = 0.2f; break;
    }
    k.glow = s.colour * s.glow; k.rough = std::max(0.04f, k.rough); return k;
}

// ----------------------------------------------------------------------------------------------------------------------------- light
static V outside(V d)                           // the sky and the other factories behind the windows
{
    const float x = d.x / std::max(0.05f, d.z), y = d.y / std::max(0.05f, d.z); V c = mix(rgb(250, 238, 214), rgb(150, 192, 222), smooth(0.05f, 0.45f, 0.10f - y)) * 1.5f;
    const V far = rgb(178, 184, 190) * 1.05f, near = rgb(120, 126, 134) * 0.9f; const float a = x * 18.0f, b = x * 9.0f + 3.3f; const int i = (int)std::floor(a), j = (int)std::floor(b);
    if (y > 0.055f - 0.075f * hash(i, 1, 1)) c = far;
    if (hash(i, 5, 2) > 0.72f && std::fabs(a - (float)i - 0.5f) < 0.10f && y > -0.13f) c = far;
    if (y > 0.09f - 0.06f * hash(j, 2, 7)) c = near;
    return c;
}
static V env(V d, bool seen)
{
    if (flat) return V{ 1.0f, 0.97f, 0.92f } * (fill * (0.20f + 1.0f * smooth(0.15f, 0.75f, -d.y * 0.8f - d.x * 0.25f + 0.1f)));
    if (d.z > 0.0f && hall) return seen ? outside(d) : V{};
    return V{ 1.0f, 0.96f, 0.90f } * (fill * (0.42f + 0.65f * smooth(0.0f, 0.8f, -d.y)));
}
static V hemi(V n, Rnd& r)
{
    const float a = 6.2831853f * r(), z = 1 - 2 * r(), q = std::sqrt(std::max(0.0f, 1 - z * z)); return norm(n * 1.0001f + V{ q * std::cos(a), q * std::sin(a), z });
}
static bool open(V p, V d, float far) { float t = far; return trace(p, d, t, true) < 0; }
static V shine(V o, V d, Rnd& r, float& alpha)
{
    V sum, weight = { 1, 1, 1 }; bool seen = true; alpha = 1;
    for (int depth = 0; depth < 6; ++depth)
    {
        float t = 1e6f; const int id = trace(o, d, t);
        if (hall && depth == 0 && sunLight.x > 0)      // dust in the beams of light
        {
            const float to = std::min(t, 30.0f), at = to * r(); if (at > 9.0f && open(o + d * at, sunDir, 60)) sum = sum + sunLight * (0.0011f * to);
        }
        if (id < 0) { if (depth == 0 && !hall && !flat) alpha = 0; const V e = env(d, seen); V got = weight * e; if (depth && !seen) got = { std::min(got.x, 3.0f), std::min(got.y, 3.0f), std::min(got.z, 3.0f) }; if (depth || hall) sum = sum + got; break; }
        const Shape& s = shapes[id]; const V p = o + d * t; const V g = shapeNormal(s, s.local(p - s.at)); Look k = look(s, p, g);
        if (dot(k.n, d) > -0.02f) k.n = g;
        sum = sum + weight * k.glow;
        const V from = p + g * 0.003f; const float c = std::max(0.0f, -dot(k.n, d)), schlick = std::pow(1 - c, 5.0f);
        const V f0 = mix(V{ k.coat, k.coat, k.coat }, k.colour, k.metal); const V f = f0 + (V{ 1, 1, 1 } - f0) * (schlick * (1 - k.rough) * (1 - k.rough));
        const float ps = std::min(0.95f, std::max(0.08f, (f.x + f.y + f.z) / 3));
        if (r() < ps)                           // reflected
        {
            const float a = k.rough * k.rough, u = r(), z = std::sqrt((1 - u) / (1 + (a * a - 1) * u)), q = std::sqrt(std::max(0.0f, 1 - z * z)), h = 6.2831853f * r();
            const V tx = norm(std::fabs(k.n.x) > 0.7f ? cross(k.n, { 0, 1, 0 }) : cross(k.n, { 1, 0, 0 })), ty = cross(k.n, tx), m = norm(tx * (q * std::cos(h)) + ty * (q * std::sin(h)) + k.n * z);
            d = norm(d - m * (2 * dot(d, m))); if (dot(d, g) <= 0) break;
            weight = weight * f * (1 / ps); seen = k.rough < 0.5f || !hall; o = from;
            for (const Rect& l : lamps)         // the lamps are not shapes, so they are looked for here
            {
                const float dn = dot(d, l.n); if (dn >= -1e-4f) continue; const float q2 = dot(l.at - o, l.n) / dn; if (q2 <= 0) continue; const V e = o + d * q2 - l.at;
                if (std::fabs(dot(e, l.u)) < dot(l.u, l.u) && std::fabs(dot(e, l.v)) < dot(l.v, l.v) && open(o, d, q2 - 0.01f)) { const V a2 = weight * l.light; sum = sum + V{ std::min(a2.x, 4.0f), std::min(a2.y, 4.0f), std::min(a2.z, 4.0f) }; }
            }
            continue;
        }
        weight = weight * k.colour * ((1 - k.metal) / (1 - ps)); seen = false;
        if (sunLight.x > 0) { const V j = norm(sunDir + V{ r() - 0.5f, r() - 0.5f, r() - 0.5f } * 0.025f); const float cs = dot(k.n, j); if (cs > 0 && dot(g, j) > 0 && open(from, j, 60)) sum = sum + weight * sunLight * (cs * 0.3183f); }
        for (const Rect& l : lamps)
        {
            const V q = l.at + l.u * (2 * r() - 1) + l.v * (2 * r() - 1) - from; const float d2 = dot(q, q), len = std::sqrt(d2); const V e = q * (1 / len); const float cs = dot(k.n, e), cl = -dot(e, l.n);
            if (cs > 0 && cl > 0 && dot(g, e) > 0 && open(from, e, len - 0.01f)) sum = sum + weight * l.light * (cs * cl * l.area / (d2 * 3.14159f));
        }
        o = from; d = hemi(k.n, r); if (dot(d, g) <= 0) break;
        if (depth > 2) { const float go = std::min(0.9f, std::max(weight.x, std::max(weight.y, weight.z))); if (r() > go) break; weight = weight * (1 / go); }
    }
    return sum;
}

// ---------------------------------------------------------------------------------------------------------------------------- scenes
static const V kPads[6] = { rgb(224, 46, 32), rgb(38, 118, 220), rgb(148, 78, 204), rgb(248, 188, 28), rgb(232, 228, 216), rgb(255, 255, 255) };
static const V kGreen = rgb(62, 124, 108), kSteel = rgb(168, 170, 172), kYellow = rgb(236, 178, 34), kCream = rgb(232, 224, 202), kBrass = rgb(214, 164, 78);
static const V kAlong = { 0, -0.4351f, 0.9003f }, kUp = { 0, -0.9003f, -0.4351f };
static V px(float x, float y, float z) { return { (x - 562) / 900 * z, (y - 200) / 900 * z, z }; }

static void gear(V at, float radius, int teeth, float half, int mat, V colour, float turn)
{
    rod(at, radius * 0.86f, half, ZZ, mat, colour, 0.015f);
    for (int i = 0; i < teeth; ++i) { const float a = ((float)i + turn) * 6.2831853f / (float)teeth; const V e = { std::cos(a), std::sin(a), 0 }; add(at + e * (radius * 0.90f), { radius * 0.13f, radius * 1.45f / (float)teeth, half }, mat, colour, 0.014f, 0.02f, e, { -e.y, e.x, 0 }); }
    rod(at + V{ 0, 0, -half }, radius * 0.60f, 0.012f, ZZ, mat, colour * 0.45f, 0.008f);
    const int holes = teeth == 12 ? 4 : teeth == 9 ? 3 : 5;         // after three teeth the gear looks as before
    for (int i = 0; i < holes; ++i) { const float a = ((float)i / (float)holes + turn / (float)teeth) * 6.2831853f; rod(at + V{ std::cos(a) * radius * 0.38f, std::sin(a) * radius * 0.38f, -half - 0.012f }, radius * 0.13f, 0.012f, ZZ, DARK, rgb(24, 22, 20), 0.004f); }
    rod(at + V{ 0, 0, -half - 0.02f }, radius * 0.20f, 0.05f, ZZ, STEEL, kSteel, 0.02f);
}
static void gears(int step) { const float z = 12.98f, t = (float)step / 8.0f; gear(px(738, 101, z), 0.50f, 12, 0.05f, BRASS, kBrass, t); gear(px(795, 124, z), 0.36f, 9, 0.05f, STEEL, kSteel, 0.5f - t); gear(px(799, 78, z), 0.29f, 9, 0.05f, PAINT, rgb(204, 52, 36), 0.3f + t); }
static void frame(float x0, float y0, float x1, float y1, float z, float w)
{
    const V a = px(x0, y0, z), b = px(x1, y1, z), m = (a + b) * 0.5f, h = (b - a) * 0.5f;
    add({ m.x, m.y, z + 0.015f }, { h.x, h.y, 0.02f }, GLASS, rgb(18, 22, 24), 0.01f);
    for (float s : { -1.0f, 1.0f }) { add({ m.x + s * h.x, m.y, z }, { w, h.y + w, 0.09f }, STEEL, kSteel, 0.05f, 0.05f); add({ m.x, m.y + s * h.y, z }, { h.x + w, w, 0.09f }, STEEL, kSteel, 0.05f, 0.05f); }
}
static void bolts(float x0, float y0, float x1, float y1, float z) { for (float x : { x0, x1 }) for (float y : { y0, y1 }) rod(px(x, y, z), 0.055f, 0.045f, ZZ, STEEL, kSteel * 0.8f, 0.02f); }
static void hoist(float x0, float x1)           // the box of a machine that hangs from the roof
{
    const V a = px(x0, 42, 13), b = px(x1, 200, 13), m = (a + b) * 0.5f;
    add({ m.x, m.y, 13.65f }, { (b.x - a.x) / 2, (b.y - a.y) / 2, 0.65f }, PAINT, kGreen, 0.05f, 0.12f);
    for (float s : { -0.75f, 0.75f }) rod({ m.x + s, -5.0f, 13.6f }, 0.06f, 2.8f, Y, STEEL, kSteel);
    bolts(x0 + 9, 51, x1 - 9, 191, 12.98f);
}
static void sceneHall(int missed)
{
    hall = true; sunDir = norm({ -0.10f, -0.56f, 0.76f }); sunLight = V{ 1.0f, 0.86f, 0.64f } * 15.0f; fill = 0.85f;
    const float ground = 4.35f, back = 27.5f;
    add({ 0, ground + 0.5f, 18 }, { 30, 0.5f, 14 }, CONCRETE, {}, 0.001f);
    const float w0 = 3.7f, w1 = 8.3f, top = -6.5f, low = 2.1f;        // the back wall with two tall windows
    add({ 0, (low + ground) / 2, back + 0.25f }, { 12, (ground - low) / 2, 0.25f }, BRICK, {}, 0.001f); add({ 0, (top - 11) / 2, back + 0.25f }, { 12, (top + 11) / 2, 0.25f }, BRICK, {}, 0.001f); add({ 0, (top + low) / 2, back + 0.25f }, { w0, (low - top) / 2, 0.25f }, BRICK, {}, 0.001f);
    for (float s : { -1.0f, 1.0f })
    {
        add({ s * (w1 + 12) / 2, (top + low) / 2, back + 0.25f }, { (12 - w1) / 2, (low - top) / 2, 0.25f }, BRICK, {}, 0.001f); add({ s * 9.6f, -3, 19 }, { 0.2f, 8, 9 }, BRICK, {}, 0.001f);
        add({ s * (w0 + w1) / 2, low, back - 0.05f }, { (w1 - w0) / 2 + 0.15f, 0.09f, 0.16f }, CONCRETE, {}, 0.02f);
        for (int i = 0; i <= 5; ++i) add({ s * (w0 + (w1 - w0) * (float)i / 5), (top + low) / 2, back + 0.2f }, { i % 5 ? 0.035f : 0.08f, (low - top) / 2, 0.06f }, WORN, rgb(58, 66, 66), 0.01f);
        for (int i = 0; i <= 8; ++i) add({ s * (w0 + w1) / 2, top + (low - top) * (float)i / 8, back + 0.2f }, { (w1 - w0) / 2, i % 8 ? 0.032f : 0.07f, 0.06f }, WORN, rgb(58, 66, 66), 0.01f);
        lamp({ s * (w0 + w1) / 2, (top + low) / 2, back + 0.45f }, { -(w1 - w0) / 2, 0, 0 }, { 0, (low - top) / 2, 0 }, V{ 0.85f, 1.0f, 1.15f } * 1.5f); if (lamps.back().n.z > 0) { lamps.back().n = lamps.back().n * -1; }
        for (float e : { -0.22f, 0.22f }) add({ s * 6.35f + e, -3, 21 }, { 0.035f, 7.4f, 0.24f }, WORN, rgb(92, 104, 108), 0.01f);       // column
        add({ s * 6.35f, -3, 21 }, { 0.22f, 7.4f, 0.03f }, WORN, rgb(92, 104, 108), 0.01f); add({ s * 6.35f, ground - 0.06f, 21 }, { 0.42f, 0.06f, 0.42f }, WORN, rgb(92, 104, 108), 0.02f);
        rod({ s * 3.35f, -2, 26.6f }, 0.17f, 7, Y, COPPER, rgb(196, 112, 70)); rod({ s * 3.35f, 1.2f, 26.6f }, 0.23f, 0.08f, Y, STEEL, kSteel); rod({ s * 3.35f, -2.2f, 26.6f }, 0.23f, 0.08f, Y, STEEL, kSteel);
    }
    add({ 0, -10.5f, 18 }, { 12, 0.3f, 10 }, DARK, rgb(70, 66, 62), 0.01f);
    lamp({ 0, -9.6f, 14 }, { 6, 0, 0 }, { 0, 0, 3.5f }, V{ 1.0f, 0.95f, 0.86f } * 3.4f); if (lamps.back().n.y < 0) lamps.back().n = lamps.back().n * -1;
    // the press that makes the pads
    add({ 0, -2, 26.3f }, { 3.0f, 6.35f, 1.0f }, PAINT, kGreen, 0.06f, 0.1f); add({ 0, -4.55f, 25.28f }, { 2.15f, 0.55f, 0.04f }, LIGHT, rgb(255, 130, 44), 0.01f).glow = 1.5f; add({ 0, -5.02f, 25.0f }, { 2.45f, 0.13f, 0.12f }, HAZARD, {}, 0.02f);
    for (float y : { -0.6f, 1.4f, 3.2f }) for (float x : { -2.6f, -1.3f, 0.0f, 1.3f, 2.6f }) rod({ x, y, 25.3f }, 0.07f, 0.06f, ZZ, STEEL, kSteel);
    add({ 0, 2.3f, 25.28f }, { 2.0f, 0.55f, 0.05f }, STEEL, kSteel * 0.6f, 0.02f); for (int i = 0; i < 6; ++i) add({ 0, 1.9f + 0.16f * (float)i, 25.2f }, { 1.8f, 0.03f, 0.05f }, DARK, rgb(30, 30, 30), 0.01f);
    // belts
    const V mid = V{ 0, 7.533f - 0.4833f * 18.5f, 18.5f };
    for (int l = 0; l < 4; ++l)
    {
        const float x = (float)l - 1.5f; add(mid + V{ x, 0, 0 } - kUp * 0.15f, { 0.455f, 7.22f, 0.15f }, RUBBER, {}, 0.02f, 0.02f, { 1, 0, 0 }, kAlong, kUp);
        rod({ x, 1.733f + 0.15f, 12.02f }, 0.15f, 0.45f, X, STEEL, kSteel * 0.9f, 0.03f);
    }
    for (float x : { -1.0f, 0.0f, 1.0f }) add(mid + V{ x, 0, 0 } - kUp * 0.12f, { 0.03f, 7.25f, 0.15f }, STEEL, kSteel * 0.7f, 0.01f, 0.01f, { 1, 0, 0 }, kAlong, kUp);
    for (float x : { -2.09f, 2.09f })
    {
        add(mid + V{ x, 0, 0 } - kUp * 0.16f, { 0.075f, 7.35f, 0.25f }, WORN, kYellow, 0.03f, 0.03f, { 1, 0, 0 }, kAlong, kUp);
        for (float z : { 12.9f, 18.0f, 23.0f }) { const float y = 7.533f - 0.4833f * z + 0.3f; add({ x * 0.95f, (y + ground) / 2, z }, { 0.09f, (ground - y) / 2, 0.09f }, WORN, rgb(110, 118, 120), 0.02f); add({ x * 0.95f, ground - 0.03f, z }, { 0.2f, 0.03f, 0.2f }, STEEL, kSteel * 0.7f, 0.01f); }
    }
    for (float z : { 12.9f, 18.0f }) add({ 0, z < 13 ? 3.1f : 2.2f, z }, { 1.98f, 0.06f, 0.05f }, WORN, rgb(110, 118, 120), 0.02f);
    add({ 0, 2.17f, 12.16f }, { 2.17f, 0.13f, 0.06f }, HAZARD, {}, 0.02f);
    // machines NEXT (left) and gears (right)
    hoist(278, 436); frame(299, 89, 415, 159, 12.97f, 0.065f); { const V a = px(357, 62.5f, 12.95f); add(a, { 0.84f, 0.18f, 0.05f }, WORN, rgb(40, 38, 36), 0.02f, 0.06f); } add(px(357, 182, 12.97f), { 0.94f, 0.09f, 0.04f }, HAZARD, {}, 0.02f);
    hoist(688, 846); frame(698, 54, 836, 158, 12.97f, 0.05f); for (float x : { 716.0f, 752.0f }) { rod(px(x, 181, 12.98f), 0.23f, 0.06f, ZZ, BRASS, kBrass, 0.03f); rod(px(x, 181, 12.93f), 0.19f, 0.03f, ZZ, ENAMEL, rgb(244, 240, 226), 0.005f); }
    for (int i = 0; i < 3; ++i) { rod(px(786 + 20 * (float)i, 181, 12.98f), 0.115f, 0.05f, ZZ, STEEL, kSteel, 0.02f); static const V c[3] = { rgb(230, 40, 26), rgb(244, 180, 30), rgb(60, 190, 80) }; Shape& s = rod(px(786 + 20 * (float)i, 181, 12.94f), 0.085f, 0.06f, ZZ, LIGHT, c[i], 0.055f); if (missed == 4 || (i > 0 && i >= 3 - missed)) s.colour = s.colour * 0.12f; else s.glow = missed == 3 ? 1.6f : 0.9f; }
    // things that stand around
    auto barrel = [&](float x, float z, V c, float y = 0) { rod({ x, ground - 0.8f - y, z }, 0.52f, 0.8f, Y, PAINT, c, 0.04f); for (float h : { 0.06f, 0.55f, 1.05f, 1.55f }) rod({ x, ground - h - y, z }, 0.545f, 0.035f, Y, PAINT, c, 0.02f); };
    barrel(-5.35f, 19.6f, rgb(58, 96, 128)); barrel(-4.1f, 20.6f, rgb(176, 72, 48)); barrel(-4.75f, 18.3f, rgb(196, 146, 46));
    auto crate = [&](float x, float y, float z, float h) { add({ x, y, z }, { h * 0.94f, h * 0.94f, h * 0.94f }, WOOD, {}, 0.01f); for (float s : { -1.0f, 1.0f }) { add({ x, y + s * h * 0.85f, z - h * 0.95f }, { h, h * 0.14f, 0.05f }, WOOD, {}, 0.01f); add({ x + s * h * 0.85f, y, z - h * 0.97f }, { h * 0.14f, h, 0.05f }, WOOD, {}, 0.01f); } add({ x, y, z - h * 0.93f }, { h * 1.05f, h * 0.12f, 0.04f }, WOOD, {}, 0.01f, 0.01f, { 0.7071f, 0.7071f, 0 }, { -0.7071f, 0.7071f, 0 }); };
    crate(4.7f, ground - 0.72f, 19.2f, 0.72f); crate(5.6f, ground - 0.55f, 17.6f, 0.55f); crate(4.55f, ground - 1.94f, 19.3f, 0.5f);
    for (float z : { 12.12f, 12.62f }) add({ 0, ground - 0.035f, z }, { 9, 0.035f, 0.045f }, STEEL, kSteel, 0.01f);
    for (int i = -9; i < 10; ++i) add({ (float)i * 0.5f, ground - 0.01f, 12.37f }, { 0.09f, 0.012f, 0.45f }, WOOD, {}, 0.005f);
}
static void studio() { hall = false; fill = 0.62f; lamp({ -3, -9.6f, 9 }, { 5, 0, 0 }, { 0, 0, 4 }, V{ 1.0f, 0.94f, 0.84f } * 3.0f); if (lamps.back().n.y < 0) lamps.back().n = lamps.back().n * -1; }
static void sledShapes()
{
    add({ 0, 4.02f, 12.4f }, { 1.453f, 0.10f, 0.40f }, WORN, kYellow, 0.03f, 0.03f); add({ 0, 4.03f, 11.99f }, { 1.42f, 0.085f, 0.02f }, HAZARD, {}, 0.01f);
    for (float x : { -1.13f, 1.13f }) { rod({ x, 4.18f, 12.06f }, 0.15f, 0.07f, ZZ, STEEL, kSteel * 0.7f, 0.03f); rod({ x, 4.18f, 11.98f }, 0.05f, 0.03f, ZZ, BRASS, kBrass, 0.02f); }
}
// --- the page, seen straight from the front; 1 = 75 pixels
static V pt(float x, float y, float z) { return { x / 75, y / 75, z }; }
static void plate(float x, float y, float w, float h, V c, int mat = ENAMEL, float z = -0.05f, float R = 9, bool screws = true)
{
    add(pt(x + w / 2, y + h / 2, z), { w / 150, h / 150, 0.05f }, mat, c, 0.025f, R / 75);
    if (screws) for (float sx : { x + 9, x + w - 9 }) for (float sy : { y + 9, y + h - 9 }) { rod(pt(sx, sy, z - 0.05f), 0.052f, 0.022f, ZZ, STEEL, kSteel, 0.02f); const float a = sx * 1.7f + sy; add(pt(sx, sy, z - 0.071f), { 0.045f, 0.009f, 0.003f }, DARK, rgb(30, 28, 26), 0.001f, 0, { std::cos(a), std::sin(a), 0 }, { -std::sin(a), std::cos(a), 0 }); }
}
static void sunk(float x, float y, float w, float h, V c, int mat, float R = 6)     // something behind a dark rim
{
    add(pt(x + w / 2, y + h / 2, -0.10f), { w / 150 + 0.03f, h / 150 + 0.03f, 0.025f }, STEEL, rgb(70, 70, 72), 0.02f, (R + 2) / 75); add(pt(x + w / 2, y + h / 2, -0.115f), { w / 150, h / 150, 0.02f }, mat, c, 0.004f, R / 75);
}
static void knob(float x, float y) { rod(pt(x, y, -0.12f), 28 / 75.0f, 0.03f, ZZ, DARK, rgb(26, 26, 28), 0.02f); rod(pt(x, y, -0.22f), 17 / 75.0f, 0.13f, ZZ, PLASTIC, rgb(54, 54, 58), 0.045f); rod(pt(x, y, -0.35f), 12 / 75.0f, 0.02f, ZZ, STEEL, kSteel, 0.012f); }
static void scenePanel(int lit, int wheel, bool start)
{
    flat = true; lamp({ 5, -4.5f, -7 }, { 6, 0, 0 }, { 0, 1.2f, -1.2f }, V{ 1.0f, 0.95f, 0.86f } * 3.3f); { Rect& l = lamps.back(); if (dot(l.n, V{ 8.5f, 4.2f, 0 } - l.at) < 0) l.n = l.n * -1; }
    for (int i = 0; i < 6; ++i) for (int j = 0; j < 3; ++j) { const float x = (float)i * 214, y = (float)j * 210; add(pt(x + 107, y + 105, 0.05f), { 106.4f / 75, 104.4f / 75, 0.05f }, SHEET, rgb(120, 128, 126), 0.012f, 0.02f); for (int k = 0; k < 6; ++k) for (float e : { 7.0f, 203.0f }) rod(pt(x + 12 + (float)k * 38, y + e, 0.0f), 0.045f, 0.02f, ZZ, STEEL, rgb(140, 142, 140), 0.018f); }
    plate(10, 8, 236, 78, kCream); plate(10, 94, 236, 330, kCream); plate(10, 432, 236, 102, kCream); plate(878, 8, 392, 196, kCream);
    add(pt(562, 272, -0.03f), { 308 / 75.0f, 266 / 75.0f, 0.06f }, PAINT, rgb(74, 78, 80), 0.03f, 0.14f);
    for (int i = 0; i < 4; ++i) { sunk(22, 130 + 72 * (float)i, 212, 64, rgb(34, 35, 38), PLASTIC); for (int q = 0; q < 12; ++q) { Shape& s = add(pt(40.5f + 16 * (float)q, 130 + 72 * (float)i + 47, -0.135f), { 6 / 75.0f, 6.5f / 75, 0.03f }, LIGHT, q < lit ? kPads[i] : kPads[i] * 0.10f, 0.02f, 0.035f); s.glow = q < lit ? 0.9f : 0.0f; } }
    if (wheel >= 0) gear(pt(212, 150, -0.15f), 14 / 75.0f, 9, 0.025f, PAINT, wheel < 400 ? kPads[wheel / 100] : rgb(96, 94, 92), (float)(wheel % 100) / 6.0f);
    sunk(20, 442, 216, 82, rgb(158, 192, 156), LCD); for (float x : { 44.0f, 212.0f }) gear(pt(x, 47, -0.13f), 25 / 75.0f, 10, 0.03f, x < 100 ? BRASS : STEEL, x < 100 ? kBrass : kSteel, 0.25f);
    for (int i = 0; i < 8; ++i) { const float x = 894 + (float)(i % 4) * 91 + 43, y = (i < 4 ? 46.0f : 126.0f) + 35; add(pt(x, y, -0.10f), { 43 / 75.0f, 35 / 75.0f, 0.03f }, PLASTIC, rgb(34, 34, 36), 0.02f, 0.12f); add(pt(x, y, -0.17f), { 37 / 75.0f, 29 / 75.0f, 0.11f }, PLASTIC, rgb(206, 44, 30), 0.075f, 0.14f); }
    add(pt(1074, 114, -0.34f), { 152 / 75.0f, 31 / 75.0f, 0.03f }, WORN, kYellow, 0.015f, 0.06f); for (float y : { 90.0f, 138.0f }) add(pt(1074, y, -0.375f), { 148 / 75.0f, 5 / 75.0f, 0.006f }, HAZARD, {}, 0.002f);
    for (int i = 0; i < 5; ++i) { const float x = 878 + 200 * (float)(i / 4), y = 212 + 82 * (float)(i % 4); plate(x, y, 192, 76, kCream); knob(x + 38, y + 38); }
    plate(1078, 294, 192, 240, kCream);
    auto tile = [&](float x, float y, int c) { add(pt(x, y, -0.13f), { 0.122f, 0.116f, 0.05f }, PLASTIC, c < 0 ? rgb(150, 148, 142) : kPads[c], 0.04f, 0.05f); };
    for (int n = 0; n < 4; ++n) tile(1100, 392 - 19 * (float)n, 0);
    for (int n = 0; n < 4; ++n) tile(1146 + 20 * (float)(n % 2), 392 - 19 * (float)(n / 2), 1);
    for (int n = 0; n < 9; ++n) tile(1202 + 20 * (float)(n % 3), 392 - 19 * (float)(n / 3), n % 2 ? -1 : 3);
    plate(254, 544, 616, 76, kCream); sunk(270, 554, 584, 56, rgb(158, 192, 156), LCD); plate(878, 544, 392, 76, kCream); sunk(894, 554, 360, 56, rgb(158, 192, 156), LCD);
    for (int i = 0; i < 2; ++i) { const float x = i ? 108.0f : 10.0f, w = i ? 138.0f : 90.0f; add(pt(x + w / 2, 582, -0.04f), { w / 150, 38 / 75.0f, 0.06f }, PLASTIC, rgb(40, 40, 42), 0.02f, 0.13f); add(pt(x + w / 2, 581, -0.13f), { w / 150 - 0.06f, 32 / 75.0f, 0.10f }, PLASTIC, i ? (start ? rgb(66, 158, 72) : kYellow) : rgb(206, 44, 30), 0.06f, 0.12f); }
}
static void sceneSign()
{
    flat = true; lamp({ 3, -5, -7 }, { 6, 0, 0 }, { 0, 1.2f, -1.2f }, V{ 1.0f, 0.95f, 0.86f } * 3.3f); { Rect& l = lamps.back(); if (dot(l.n, V{ 3, 1, 0 } - l.at) < 0) l.n = l.n * -1; }
    plate(0, 0, 430, 124, kCream, ENAMEL, -0.05f, 10); for (float y : { 11.0f, 113.0f }) add(pt(215, y, -0.105f), { 192 / 75.0f, 6 / 75.0f, 0.01f }, HAZARD, {}, 0.003f);
}

int main(int argc, char** argv)
{
    if (argc < 9) return 1;
    const std::string scene = argv[1]; const float x0 = (float)std::atof(argv[3]), y0 = (float)std::atof(argv[4]), w = (float)std::atof(argv[5]), h = (float)std::atof(argv[6]), scale = (float)std::atof(argv[7]); const int samples = std::atoi(argv[8]);
    const int number = scene.back() >= '0' && scene.back() <= '9' ? std::atoi(scene.c_str() + scene.find_first_of("0123456789")) : 0;
    const std::string kind = scene.substr(0, scene.find_first_of("0123456789"));
    if (kind == "hall" || kind == "lamps") sceneHall(number); else if (kind == "panel" || kind == "start" || kind == "card" || kind == "wheel") scenePanel(kind == "card" ? number : 0, kind == "wheel" ? number : -1, kind == "start"); else if (kind == "sign") sceneSign(); else studio();
    if (kind == "sled") sledShapes();
    if (scene.rfind("gears", 0) == 0) gears(number);
    const int mat = number == 4 ? JOKER : PLASTIC;
    if (scene.rfind("pad", 0) == 0) add(V{ 0, 1.733f, 12 } + kAlong * 0.335f + kUp * 0.085f, { 0.427f, 0.335f, 0.085f }, mat, kPads[number], 0.045f, 0.07f, { 1, 0, 0 }, kAlong, kUp);
    if (scene.rfind("pile", 0) == 0) add({ 0, 3.60f, 12.31f }, { 0.447f, 0.31f, 0.10f }, mat, kPads[number], 0.045f, 0.07f, { 1, 0, 0 }, { 0, 0, 1 }, { 0, 1, 0 }).glow = number == 5 ? 0.5f : 0.0f;
    if (scene.rfind("next", 0) == 0) { const V up = norm({ 0, -0.80f, -0.60f }); add({ 0, 0, 12.6f }, { 0.60f, 0.44f, 0.13f }, mat, kPads[number], 0.06f, 0.09f, { 1, 0, 0 }, cross(up, { 1, 0, 0 }), up); }
    for (int i = 0; i < (int)shapes.size(); ++i) order.push_back(i);
    if (!shapes.empty()) build(0, (int)shapes.size());
    const int W = (int)std::lround(w * scale), H = (int)std::lround(h * scale); std::vector<uint8_t> out((size_t)(W * H * 4)); std::atomic<int> row{ 0 };
    auto work = [&] { for (int y; (y = row++) < H;) for (int x = 0; x < W; ++x)
    {
        Rnd r{ (uint32_t)(y * 7919 + x * 104729 + 12345) | 1u }; for (int i = 0; i < 6; ++i) r();
        V sum; float cover = 0;
        for (int s = 0; s < samples; ++s)
        {
            const float px_ = x0 + ((float)x + r()) / scale, py = y0 + ((float)y + r()) / scale; float a; V c = flat ? shine(pt(px_, py, -6), { 0, 0, 1 }, r, a) : shine({ 0, 0, 0 }, norm({ (px_ - 562) / 900, (py - 200) / 900, 1 }), r, a);
            const float m = std::max(c.x, std::max(c.y, c.z)); if (m > 5) c = c * (5 / m);
            if (a > 0) { sum = sum + c; cover += 1; }
        }
        const V c = sum * (1 / std::max(1.0f, cover)); auto tone = [](float v) { v *= 0.80f; v = (v * (2.51f * v + 0.03f)) / (v * (2.43f * v + 0.59f) + 0.14f); return (uint8_t)std::lround(255 * std::pow(clamp01(v), 1 / 2.2f)); };
        uint8_t* p = &out[(size_t)((y * W + x) * 4)]; p[0] = tone(c.x); p[1] = tone(c.y); p[2] = tone(c.z); p[3] = (uint8_t)std::lround(255 * cover / (float)samples);
    } };
    std::vector<std::thread> t; for (unsigned i = 0, n = std::max(2u, std::thread::hardware_concurrency() - 2); i < n; ++i) t.emplace_back(work); for (auto& q : t) q.join();
    std::FILE* f = std::fopen(argv[2], "wb"); if (!f) return 1; std::fwrite(out.data(), 1, out.size(), f); std::fclose(f); return 0;
}
