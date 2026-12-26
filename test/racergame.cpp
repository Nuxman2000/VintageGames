// The bare racing game with robots of different skill at the wheel: how far do they get?
#include "racer_game.h"
#include <cstdio>
#include <initializer_list>
using namespace racer;
struct Result { double distance; int stage, crashes, passed; double sand, seconds, top; };
static Result drive(uint32_t seed, float gas, float foresight, bool brakes, bool dodge, bool wheel, int traffic) {
    Game g; g.seed = seed * 7919u + 5u; g.newGame(); g.wheel = wheel; g.traffic = traffic; Result r{}; float steer = 0, goal = 0, aim = 0; double looked = -1;
    while (g.state == State::Drive && r.seconds < 900) {
        if (dodge && (r.seconds - looked > (foresight > 0.9f ? 0.12 : 0.4))) {      // looks up now and then and takes the lane with the most room
            looked = r.seconds; float best = -1; for (float lane : { goal, 0.0f, -0.64f, 0.64f }) { float room = 90; for (const Car& c : g.car) if (c.on && c.ahead > -1 && std::fabs(c.x - lane) < 0.42f) room = std::fmin(room, c.ahead);
                room -= 14 * std::fabs(lane - g.x); if (room > best + 6) { best = room; aim = lane; } } goal = aim; }
        float want = wheel ? (goal - g.x) * 1.6f - g.push / 1.6f * foresight : (goal - g.push * foresight) / 1.15f;
        want = Game::clampf(want, -1, 1); steer += Game::clampf(want - steer, -0.006f, 0.006f); g.steer = steer;     // a hand needs time
        g.gas = gas; g.brake = 0; if (brakes && std::fabs(g.bend) > 0.55f && g.speed > 0.85f * kTop) g.gas = 0.7f;
        int e = g.tick(0.002f); r.seconds += 0.002; if (e & kCrash) ++r.crashes; if (e & kPassed) ++r.passed; if (g.onSand()) r.sand += 0.002; r.top = std::fmax(r.top, g.speed * 3.6);
    }
    r.distance = g.distance; r.stage = g.stage; return r;
}
int main() {
    int fails = 0; float sum = 0; for (double d = 0; d < kStage; d += 1) sum += std::fabs(Game::roadBend(d, 1)); std::printf("INFO average bend %.2f\n", sum / kStage);
    struct { const char* name; float gas, foresight; bool brakes, dodge, wheel; int least, most; } kind[] = {
        { "asleep, full gas", 1, 0, false, false, false, 1, 2 }, { "beginner", 0.85f, 0.6f, false, true, false, 1, 4 },
        { "good", 1, 0.95f, true, true, false, 5, 14 }, { "good, steering wheel", 1, 1, true, true, true, 5, 14 } };
    for (auto& k : kind) { double st = 0, cr = 0, sa = 0, se = 0, pa = 0; const int n = 20; for (int s = 1; s <= n; ++s) { Result r = drive((uint32_t)s, k.gas, k.foresight, k.brakes, k.dodge, k.wheel, 2); st += r.stage; cr += r.crashes; sa += r.sand; se += r.seconds; pa += r.passed; }
        st /= n; const bool ok = st >= k.least && st <= k.most; fails += !ok; std::printf("%s %s: stage %.1f, %.0f s, %.1f crashes, %.1f passed, %.0f s in the sand\n", ok ? "PASS" : "FAIL", k.name, st, se / n, cr / n, pa / n, sa / n); }
    // a car in the middle lane: passing beside it must work, driving into it must not
    for (float side : { 0.0f, 0.25f, 0.36f, 0.6f }) { Game m; m.newGame(); m.traffic = 0; m.speed = 60; m.gas = 0.7f; m.x = side; m.steer = side / 1.15f; m.car[0].on = true; m.car[0].x = 0; m.car[0].ahead = 40; m.car[0].speed = 35; m.car[0].colour = 0; int all = 0; for (int i = 0; i < 1500; ++i) all |= m.tick(0.002f);
        const bool hit = all & kCrash, right = hit == (side < kTouch) && (hit || (all & kPassed)); fails += !right; std::printf("%s middle car, %.2f beside it: %s\n", right ? "PASS" : "FAIL", side, hit ? "bump" : "passed"); }
    Game g; g.newGame(); g.gas = 1; double t = 0; while (g.speed < 0.9f * kTop && t < 60) { g.tick(0.002f); g.x = 0; t += 0.002; } std::printf("INFO 0 to 270 km/h in %.1f s\n", t);
    double c = 0; g.gas = 0; while (g.speed > 0.3f * kTop && c < 60) { g.tick(0.002f); c += 0.002; } std::printf("INFO foot off: %.1f s down to 90 km/h\n", c);
    std::printf("%d failures\n", fails); return fails;
}
