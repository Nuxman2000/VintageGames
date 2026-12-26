// duel_robot.h - moves a paddle to where the next ball will arrive; fast = how quickly (1 = the whole way in a second)
#pragma once
#include "duel_new.h"
static void robot(duel::Game& g, int p, float dt, float off, float fast)
{
    using namespace duel; const Ball* b = nullptr; float soon = 1e9f;
    for (const Ball& o : g.ball) if (o.on && g.state == State::Play && (p ? o.dx > 0 && o.x > 600 : o.dx < 0 && o.x < 400)) { const float t = (kFace[p] - o.x) / o.dx; if (t < soon) { soon = t; b = &o; } }
    float y = 260; if (b) { y = b->y + b->dy * soon; const float lo = kEdge + kR, hi = kFieldH - kEdge - kR; for (int k = 0; k < 6 && (y < lo || y > hi); ++k) y = y < lo ? 2 * lo - y : 2 * hi - y; y += off * g.padHeight(p) * 0.5f; }
    const float h = g.padHeight(p), want = Game::clampf((y - kEdge - h / 2) / (kFieldH - 2 * kEdge - h), 0, 1); g.pad[p] += Game::clampf(want - g.pad[p], -fast * dt, fast * dt);
}
