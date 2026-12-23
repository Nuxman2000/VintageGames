// The pinball table without the plugin: plunger, shots of the flippers, robots that play, rules.
// An argument writes the ways of the ball as "x y" lines (for a picture).
#include "pinball_game.h"
#include <algorithm>
#include <cstdio>
#include <vector>
using namespace pinball;
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static constexpr float DT = 0.002f;
static Ball& put(Game& g, float x, float y, float vx, float vy) { g.newGame(); g.save = 0; Ball& b = g.ball[0]; b = Ball(); b.where = Where::Table; b.x = x; b.y = y; b.vx = vx; b.vy = vy; return b; }
static bool outside(const Ball& b) { return b.where == Where::Table && !(b.x > 24 && b.x < 736 && b.y > 12 && (b.x < 212 || b.x > 235)); }
static bool onDeck(const Ball& b) { return b.where == Where::Table && b.x > 346 && b.x < 610 && b.y > 66 && b.y < 225; }

int main(int argc, char** argv)
{
    FILE* f = argc > 1 ? std::fopen(argv[1], "w") : nullptr;
    // --- plunger: the power decides
    {
        int deck = 0, right = 0, neither = 0, quick = 0, letters[3] = {};
        const int N = 100;
        for (int k = 0; k < N; ++k)
        {
            Game g; g.seed = 5 + k * 31; g.newGame(); g.save = 0; g.action(true);
            for (int i = 0; i < k * 450 / N; ++i) g.tick(DT);
            g.action(false);
            bool in = false; int e = 0; double t = 0;
            for (; t < 3.5 && !(e & kLost); t += DT)
            {
                e = g.tick(DT);
                if (!in && (e & kLane)) { in = true; ++deck; for (int i = 0; i < 3; ++i) letters[i] += g.lane[i]; }
                if (!in && g.ball[0].x > 610 && g.ball[0].x < 700 && g.ball[0].y > 150) { in = true; ++right; }
                if (f && k % 12 == 0 && int(t / DT) % 4 == 0) std::fprintf(f, "0 %.1f %.1f\n", g.ball[0].x, g.ball[0].y);
            }
            if (!in) ++neither;
            if (e & kLost) ++quick;
        }
        std::printf("INFO of %d shots %d fall into the lanes (M %d, P %d, C %d), %d down at the right, %d neither, %d lost within 3.5 s\n", N, deck, letters[0], letters[1], letters[2], right, neither, quick);
        CHECK(deck > 60 && letters[0] > 8 && letters[1] > 8 && letters[2] > 8 && quick < 10, "plunger: the power decides into which lane");
    }
    // --- shots: a ball rolls down the inlane, the flipper is hit at different moments
    const char* names[6] = { "tunnel", "left ramp", "lock", "right ramp", "orbit", "sling" };
    int reach[6] = {};
    for (int side = 0; side < 2; ++side)
    {
        int hits[6] = {}, all = 0; float top = 520;
        for (int start = 0; start < 3; ++start)
            for (int k = 0; k < 90; ++k)
            {
                Game g; const float x = 292.0f + 1.0f * start; put(g, side ? 2 * kMid - x : x, 392 - 14.0f * start, 0, start * 60.0f);
                int e = 0; bool shot = false;
                for (int i = 0; i < 1500; ++i)
                {
                    const Ball& b = g.ball[0]; const float along = side ? kFlips[1].x - b.x : b.x - kFlips[0].x;
                    if (!shot && along > 2 + k * 0.95f) { shot = true; g.flipper(side, true); }
                    e = g.tick(DT); if (e & kLost) break;
                    if (!shot) continue;
                    if (f && k % 6 == 0 && i % 3 == 0) std::fprintf(f, "%d %.1f %.1f\n", 1 + side, b.x, b.y);
                    top = std::fmin(top, b.y); int h = -1;
                    if (e & kTunnelIn) h = 0;
                    if (e & kOnRamp) h = b.ramp == 0 ? 1 : 3;
                    if (e & kLockIn) h = 2;
                    if (e & kOrbit) h = 4;
                    if (e & kSlingHit) h = 5;
                    if (h >= 0) { ++hits[h]; if (h < 5) break; }
                }
                ++all;
            }
        std::printf("INFO %s flipper, %d moments:", side ? "right" : "left", all); for (int i = 0; i < 6; ++i) { std::printf(" %s %d,", names[i], hits[i]); reach[i] += hits[i]; } std::printf(" highest %.0f\n", top);
    }
    for (int i = 0; i < 5; ++i) CHECK(reach[i] >= 10, "the %s can be hit (%d of 540)", names[i], reach[i]);
    // --- the small room: the ball comes out of the tunnel, the flipper is hit at different moments
    {
        int vibe[4] = {}, beat[4] = {}, drum[2] = {}, none = 0, slow = 0; double longest = 0, up = 0, mean = 0; const int N = 240;
        for (int k = 0; k < N; ++k)
        {
            Game g; Ball& b = put(g, 260, 326, -200, -100); int e = 0; bool shot = false, hit = false, vb[4] = {}; double t = 0; g.seed = k * 77 + 1;
            for (; t < 40 && !(e & kTubeUp); t += DT)
            {
                e = g.tick(DT); if (b.where != Where::Table) continue;
                if (!shot && b.x > 62 + k * 0.29f && b.y > 390) { shot = true; up = t; g.flipper(0, true); if (std::hypot(b.vx, b.vy) < 260) ++slow; }
                if (shot && t > up + 0.4) g.flipper(0, false);
                if (f && k % 12 == 0 && int(t / DT) % 4 == 0) std::fprintf(f, "3 %.1f %.1f\n", b.x, b.y);
                if (hit) continue;                                  // only what the shot meets first
                for (int i = 0; i < 4; ++i) { if (g.vibe[i] != vb[i]) { ++vibe[i]; hit = true; } if (!g.targetUp[i]) { ++beat[i]; hit = true; } }
                if (e & kTom) { ++drum[0]; hit = true; } if (e & kConga) { ++drum[1]; hit = true; }
            }
            if (!hit) ++none; mean += t / N; if (t > 10) { std::printf("INFO stay %.0f s, shot %d:", t, k); for (int i = 0; i < 1200; ++i) { g.tick(DT); if (i % 100 == 0) std::printf(" %.0f,%.0f", b.x, b.y); } std::printf("\n"); } longest = std::max(longest, t);
        }
        std::printf("INFO small room, first contact of %d shots: V %d I %d B %d E %d, targets %d %d %d %d, TOM %d, CONGA %d, nothing %d, slow ball %d, longest stay %.1f s\n", N, vibe[0], vibe[1], vibe[2], vibe[3], beat[0], beat[1], beat[2], beat[3], drum[0], drum[1], none, slow, longest);
        for (int i = 0; i < 4; ++i) CHECK(vibe[i] >= 5, "%c of VIBE can be hit directly", "VIBE"[i]);
        CHECK(slow > N * 9 / 10, "the first shot is easy: the ball comes slowly"); CHECK(longest < 30, "and it always leaves through the tube, after %.1f s on average", mean);
    }
    // --- robots
    struct Bot { const char* name; float skill; };
    int best[3] = {};
    for (const Bot& bot : { Bot{ "nobody", 0 }, Bot{ "beginner", 0.45f }, Bot{ "player", 0.85f } })
    {
        const int idx = bot.skill == 0 ? 0 : (bot.skill < 0.6f ? 1 : 2), games = 60;
        double time = 0, deck = 0, small = 0, stuck = 0, fastest = 0; std::vector<int> scores; int n[31] = {}, layers = 0, most = 0; bool out = false; float where[2] = {}, bad[2] = {};
        for (int k = 0; k < games; ++k)
        {
            Game g; g.seed = 977 * k + 13; g.newGame(); double t = 0, hold[2] = {}, block[2] = {}, aim = 0.5, rest[3] = {}; int high = 0; float lx[3] = {}, ly[3] = {};
            for (; g.state == State::Play && t < 900; t += DT)
            {
                if (g.waitingBall() >= 0 && !g.pulling) { g.action(true); aim = g.random(); }
                if (g.pulling && g.pull >= aim) g.action(false);
                if (bot.skill > 0)
                    for (const Ball& b : g.ball)
                    {
                        if (b.where != Where::Table || b.lane) continue;
                        const int o = Game::outlane(b);
                        if (o >= 0 && g.magnet[o] && b.y > 430 && g.random() < 0.02f * bot.skill) { n[24] += (g.action(true) & kMagnet) != 0; break; }
                        for (const Flip& p : kFlips)
                        {
                            const int s = p.side; const float along = (s ? p.x - b.x : b.x - p.x) / p.length, level = p.y + along * p.length * std::sin(p.down);
                            if (hold[s] > 0 || block[s] > 0 || along < 0.15f || along > 1.05f || b.y < level - 34 || b.y > level + 8 || b.vy < -20) continue;
                            if (g.random() < 0.012f + 0.03f * along * bot.skill) { if (g.random() < 0.55f + 0.45f * bot.skill) { g.flipper(s, true); hold[s] = 0.16; } else block[s] = 0.15; }
                        }
                    }
                for (int s = 0; s < 2; ++s) { if (block[s] > 0) block[s] -= DT; if (hold[s] > 0 && (hold[s] -= DT) <= 0) { g.flipper(s, false); block[s] = 0.1; } }
                const int e = g.tick(DT);
                for (int i = 0; i < 31; ++i) n[i] += e >> i & 1;
                high = std::max(high, g.layers + 4 * g.verse);
                for (int i = 0; i < 3; ++i)
                {
                    const Ball& b = g.ball[i];
                    if (outside(b)) { out = true; bad[0] = b.x; bad[1] = b.y; }
                    if (onDeck(b)) deck += DT;
                    if (b.where == Where::Table && b.x < kRoom) small += DT;
                    if (b.where != Where::Table || b.lane || (b.y > 415 && b.x > 340 && b.x < 600 && (hold[0] > 0 || hold[1] > 0))) { rest[i] = 0; continue; }     // held by the player
                    fastest = std::max(fastest, (double)std::hypot(b.vx, b.vy));
                    if (std::fabs(b.x - lx[i]) + std::fabs(b.y - ly[i]) > 8) { lx[i] = b.x; ly[i] = b.y; rest[i] = 0; }
                    else if ((rest[i] += DT) > stuck) { stuck = rest[i]; where[0] = b.x; where[1] = b.y; }
                }
            }
            time += t; scores.push_back(g.score); layers += high; most = std::max(most, high);
        }
        std::sort(scores.begin(), scores.end()); best[idx] = scores[games / 2];
        auto per = [&](int e) { int i = 0; while (!(e >> i & 1)) ++i; return n[i] / (double)games; };
        std::printf("INFO %s: %.0f s a game, on the deck %.0f %%, in the small room %.0f %%, score %d / %d / %d; a game has bumpers %.1f, TOM+CONGA %.1f, slings %.1f, targets %.1f, letters %.1f, VIBE %.1f (complete %.2f), ramps %.1f, orbits %.1f, tunnel %.1f, tube %.1f, lock %.1f, layers %.1f (most %d), multiball %.2f, jackpots %.2f, magnet %.1f, saved %.1f\n",
                    bot.name, time / games, 100 * deck / time, 100 * small / time, scores[6], scores[30], scores[59], per(kKick) + per(kClap) + per(kHat), per(kTom) + per(kConga), per(kSlingHit), per(kTarget), per(kLane), per(kVibe), per(kVibeDone), per(kRampDone), per(kOrbit), per(kTunnelIn), per(kTubeUp), per(kLockIn),
                    layers / (double)games, most, per(kMulti), per(kJackpot), per(kMagnet), per(kSaved));
        CHECK(!out, "%s: the ball never leaves the table (%.0f, %.0f)", bot.name, bad[0], bad[1]);
        CHECK(stuck < 3.5, "never stuck: at most %.1f s at one place (%.0f, %.0f)", stuck, where[0], where[1]);
        CHECK(fastest <= 1750, "fastest ball %.0f", fastest);
        if (idx == 2) CHECK(per(kTunnelIn) >= 1 && per(kVibeDone) >= 0.05 && per(kMulti) >= 0.25, "a good player sees tunnel, party and multiball");
    }
    CHECK(best[2] > best[0] * 3 / 2, "playing pays");
    // --- rules
    { Game g; put(g, 470, 380, 0, 0); int e = 0; for (int i = 0; i < 4; ++i) e = g.action(true); CHECK(e & kTilted, "too many bumps: tilt"); g.flipper(0, true); for (int i = 0; i < 50; ++i) g.tick(DT); CHECK(g.angle[0] == kFlips[0].down && g.angle[4] == kFlips[4].down, "then the flippers are dead"); }
    { Game g; g.newGame(); g.flipper(0, true); int n = 0; while (g.angle[0] > kFlips[0].up && n < 100) { g.tick(DT); ++n; } for (int i = 0; i < 40; ++i) g.tick(DT); CHECK(n * 2 < 90 && g.angle[2] == kFlips[2].up && g.angle[4] == kFlips[4].up && g.angle[1] == kFlips[1].down && g.angle[3] == kFlips[3].down, "the left pad moves three flippers, up after %d ms", n * 2); }
    {
        Game g; put(g, 257, 430, 0, 200); const int e = g.action(true); bool back = false;
        for (int i = 0; i < 900 && !back; ++i) { g.tick(DT); back = g.ball[0].where == Where::Table && g.ball[0].x > 375 && g.ball[0].y > 400; }
        CHECK((e & kMagnet) && back && !g.magnet[0] && g.magnet[1], "magnet: the ball comes back to the flipper");
        put(g, 257, 430, 0, 200); g.magnet[0] = false; CHECK(!(g.action(true) & kMagnet), "only once");
    }
    {
        Game g; put(g, 440, 300, 0, -400); int in = 0; for (int i = 0; i < 200; ++i) { g.tick(DT); in += g.ball[0].y < 250; } CHECK(in == 0, "the deck is closed from below");
        put(g, 470, 180, 0, 0); bool out = false; for (int i = 0; i < 900; ++i) { g.tick(DT); out |= g.ball[0].y > 290; } CHECK(out, "and open from above");
    }
    {
        Game g; Ball& b = put(g, 187 - 25, 340, 200, 0); int e = 0; for (int i = 0; i < 4; ++i) { b = Ball(); b.where = Where::Table; b.x = 162; b.y = kVibeAt[i][1]; b.vx = 200; for (int q = 0; q < 20; ++q) e |= g.tick(DT); }
        const int was = g.score; g.party = std::fmax(g.party, 0); CHECK((e & kVibeDone) && g.party > 19 && g.times() == 2, "V I B E: party, double points (%d)", was);
        for (int i = 0; i < 11000; ++i) { b = Ball(); b.where = Where::Hole; b.hold = 9; g.tick(DT); } CHECK(g.party == 0 && !g.vibe[0] && g.times() == 1, "after 20 seconds the letters go out");
    }
    {
        Game g; put(g, 470, 320, 0, -300); g.layers = 5; int e = 0; for (int i = 0; i < 90; ++i) e |= g.tick(DT); CHECK((e & kLockIn) && (e & kMulti) && g.layers == 6, "last layer: multiball");
        for (int i = 0; i < 6000 && g.inPlay() < 3; ++i) g.tick(DT);
        CHECK(g.inPlay() == 3, "three balls");
        Ball& r = g.ball[0]; r = Ball(); r.where = Where::Ramp; r.along = 150; r.speed = 400; e = 0; for (int i = 0; i < 1000 && !(e & kRampDone); ++i) e |= g.tick(DT); CHECK(e & kJackpot, "a ramp during multiball: jackpot");
        g.save = 0; for (int i = 0; i < 2; ++i) { g.ball[i] = Ball(); g.ball[i].where = Where::Table; g.ball[i].x = 470; g.ball[i].y = 540; }
        g.ball[2] = Ball(); g.ball[2].where = Where::Table; g.ball[2].x = 430; g.ball[2].y = 95; g.tick(DT);
        CHECK(!g.multi && g.inPlay() == 1 && g.layers == 3 && g.verse == 1 && g.ballNo == 1, "two balls lost: next verse with one ball, the drums stay");
    }
    { Game g; put(g, 470, 540, 0, 0); g.layers = 4; const int e = g.tick(DT); CHECK((e & kLost) && g.layers == 3 && g.ballNo == 2 && g.waitingBall() == 0, "ball lost: one layer less, ball 2 waits"); }
    { Game g; put(g, 470, 540, 0, 0); g.tick(DT); CHECK(g.layers == kFirst, "kick and hat are never lost"); }
    if (f) std::fclose(f);
    std::printf("%d failures\n", fails);
    return fails;
}
