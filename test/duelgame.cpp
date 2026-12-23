// The bare Break Beat Box Duo with two robots: does the ball cross often, do the walls get cleared, are the points right?
#include "duel_game.h"
#include <cstdio>
#include <cstring>
using namespace duel;
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static void robots(Game& g, float t, float miss) {
    for (int p = 0; p < 2; ++p) {
        float best = 1e9f, y = kFieldH / 2;
        for (const Ball& b : g.ball) if (b.on && (p == 0 ? b.dx < 0 : b.dx > 0)) { const float d = (kFace[p] - b.x) / b.dx; if (d < best) { best = d; y = b.y; } }
        const float h = g.padHeight(p), want = y + h * miss * std::sin(t * 1.9f);
        g.pad[p] += Game::clampf(Game::clampf((want - kEdge - h / 2) / (kFieldH - 2 * kEdge - h), 0, 1) - g.pad[p], -0.004f, 0.004f);
    }
}
int main() {
    bool sizes = true; for (int w = 0; w < kWalls; ++w) sizes = sizes && std::strlen(wall(w)) == (size_t)kCells; CHECK(sizes, "every wall has 50 cells");
    int outside = 0, inside = 0, notUnit = 0, walls = 0, wins[2] = {}, unfinished = 0, caught = 0, most = 0, missed = 0; double time = 0, crossings = 0, longest = 0;
    for (int seed = 1; seed <= 60; ++seed) {
        Game g; g.seed = (uint32_t)seed * 7919u; g.winAt = 50; g.newGame(); double t = 0, since = 0; int before = 0; bool over = false;
        for (; t < 900 && !over; t += 0.002) {
            robots(g, (float)t, 0.62f); const int e = g.tick(0.002f, 440); over = e & kWon; walls += (e & kNewWall) != 0; caught += (e & kCaught) != 0; missed += (e & kMissed) != 0; if (g.ballsOn() > most) most = g.ballsOn();
            since += 0.002; if (g.crossings != before || g.state != State::Play) { before = g.crossings; if (since > longest) longest = since; since = 0; }
            for (const Ball& b : g.ball) { if (!b.on) continue; if (b.y < kEdge + kR - 0.1f || b.y > kFieldH - kEdge - kR + 0.1f) ++outside; if (std::fabs(b.dx * b.dx + b.dy * b.dy - 1) > 0.02f) ++notUnit;
                const int c = (int)std::floor((b.x - kCellX) / kCellW), r = (int)std::floor((b.y - kEdge) / kCellH); if (c >= 0 && c < kCols && r >= 0 && r < kRows && g.cell[r * kCols + c]) ++inside; } }
        if (!over) ++unfinished; else ++wins[g.winner()]; time += t; crossings += g.crossings; }
    CHECK(unfinished == 0, "every game to 50 ends: %.0f s on average", time / 60); CHECK(wins[0] > 12 && wins[1] > 12, "fair: %d wins left, %d right", wins[0], wins[1]);
    CHECK(time / crossings < 6, "the ball changes sides every %.1f s (longest %.0f s)", time / crossings, longest);
    CHECK(outside == 0 && inside == 0 && notUnit == 0, "ball stays in the field and out of the blocks (%d %d %d)", outside, inside, notUnit); CHECK(walls > 10 && caught > 60 && most == 3 && missed > 60, "%d new walls, %d extras caught, up to %d balls, %d missed", walls, caught, most, missed);
    { Game g; g.newGame(); while (g.state == State::Serve) g.tick(0.002f, 440); for (Ball& b : g.ball) b.on = false; for (uint8_t& c : g.cell) c = 0; Ball& b = g.ball[0]; b.on = true; b.last = 1; b.x = 100; b.y = 100; b.dx = -1; b.dy = 0; g.pad[0] = 1; g.score[0] = g.score[1] = 0; int e = 0; for (int i = 0; i < 400; ++i) e |= g.tick(0.002f, 440);
      CHECK((e & kMissed) && g.score[1] == 5 && g.score[0] == 0 && g.state == State::Serve && g.server == 0, "left misses: 5 points for right, left serves"); const float y = g.ball[0].y; g.pad[0] = 0.2f; g.tick(0.002f, 440); CHECK(g.ball[0].y < y - 50, "the waiting ball goes with the paddle"); }
    { Game g; g.newGame(); while (g.state == State::Serve) g.tick(0.002f, 0); g.cap[kBig].on = true; g.cap[kBig].way = -1; g.cap[kBig].x = 80; g.cap[kBig].y = g.padCentre(0); g.tick(0.002f, 0); CHECK(g.padHeight(0) == kBigH && g.padHeight(1) == kPadH, "BIG only for the one who catches it"); for (int i = 0; i < 10100; ++i) g.tick(0.002f, 0); CHECK(g.padHeight(0) == kPadH, "and ends after 20 s"); }
    { Game g; g.extras = false; g.winAt = 100; g.newGame(); int e = 0; for (double t = 0; t < 300; t += 0.002) { robots(g, (float)t, 0.6f); e |= g.tick(0.002f, 440); } CHECK(!(e & kCaught), "extras off: none"); }
    std::printf("%d failures\n", fails); return fails;
}
