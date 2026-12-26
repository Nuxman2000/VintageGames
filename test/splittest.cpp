// The extra with three balls: wherever the ball flies when it is caught, all balls fly back into the field and stay in play for a while.
#include <cstdio>
#include <cmath>
#define private public
#include "../src/games/breakout_new.h"
#include "../src/games/duel_new.h"
#undef private
int main()
{
    int bad = 0, same = 0, n = 0, early = 0; float steep = 1;
    for (int k = 0; k < 360; k += 3) for (int two = 0; two < 2; ++two)
    {
        breakout::Game g; g.code = 1 + k; g.seed = 77 + k; g.newGame(); g.state = breakout::State::Play; const float a = k * 3.14159265f / 180;
        for (auto& b : g.ball) b.on = false;
        g.ball[0].on = true; g.ball[0].stuck = false; g.ball[0].x = 900; g.ball[0].y = 240; g.ball[0].dx = std::cos(a); g.ball[0].dy = std::sin(a);
        if (two) { g.ball[1] = g.ball[0]; g.ball[1].y = 100; }
        g.split(); ++n; int on = 0;
        for (auto& b : g.ball) { on += b.on; bad += !(b.on && !b.stuck && b.dx < 0 && std::fabs(b.dx * b.dx + b.dy * b.dy - 1) < 0.01f); if (&b != &g.ball[0] && !(two && &b == &g.ball[1])) steep = std::fmin(steep, -b.dx); }
        same += std::fabs(g.ball[0].dy - g.ball[2].dy) < 0.02f && std::fabs(g.ball[0].y - g.ball[2].y) < 1;
        for (int i = 0; i < 100; ++i) g.tick(0.002f, 420);
        for (auto& b : g.ball) early += !b.on;
        for (int p = 0; p < 2; ++p)
        {
            duel::Game d; d.code = 1 + k; d.seed = 5 + k; d.newGame(); d.state = duel::State::Play; for (auto& b : d.ball) b.on = false;
            auto& b = d.ball[0]; b.on = true; b.x = 480; b.y = 240; b.dx = std::cos(a); b.dy = std::sin(a);
            d.split(p); for (auto& q : d.ball) bad += !(q.on && (p == 0 ? q.dx > 0 : q.dx < 0));
        }
    }
    std::printf("%s %d directions: %d balls the wrong way, %d the same way, %d gone after 0.2 s, flattest way back %.2f\n", bad || same || early ? "FAIL" : "PASS", n, bad, same, early, steep);
    return bad || same || early;
}
