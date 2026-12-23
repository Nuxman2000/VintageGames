// Break Beat Box: first the bare game with a robot at the paddle, then the plugin through its VST interface.
// An argument is the start of file names: pictures of the parameters are written there for a preview.
#include "VintageGames.cpp"
#include <cstdio>
#include <cstring>
#include <vector>
static long calls = 0; static float shown[kNumParams];
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32 i, VstIntPtr, void*, float v) {
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterAutomate) { ++calls; shown[i] = v; }
    return 0;
}
static_assert(kBoBest == 60 && kBoCap0 == 90 && kBoCell0 == 102 && kRaBest == 182 && kPage == 403 && kBeNext == 828 && kBoField == 835 && kBoLaser == 836 && kBoShown == 837 && kBoCapLaser == 838 && kBoShot0 == 840 && kPoDot0 == 855 && kPoTrail == 865 && kRaDigit0 == 866 && kNumParams == 888, "change art/breakout_skin.py too");
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
using namespace breakout;

// Follows the ball that arrives first, not perfectly
static float aim(const Game& g) {
    float best = 1e9f, y = kFieldH / 2;
    for (const Ball& b : g.ball) if (b.on && !b.stuck && b.dx > 0) { float t = (kFace - b.x) / b.dx; if (t > -5 && t < best) { best = t; y = b.y; } }
    return y;
}
static void bareGame() {
    bool sizes = true; for (int l = 1; l <= kLevels; ++l) sizes = sizes && std::strlen(level(l)) == (size_t)kCells;
    CHECK(sizes, "every level has 80 cells"); if (!sizes) return;
    int shots = 0, unfinished = 0, outside = 0, inside = 0, notUnit = 0, caught[kNumExtras] = {}, most = 0; double longest[kLevels] = {}, all = 0; int won = 0;
    for (int seed = 1; seed <= 24; ++seed) for (int l = 1; l <= kLevels; ++l) {
        Game g; g.seed = (uint32_t)seed * 7919u; g.newGame(); g.loadLevel(l); g.park(); g.launch(); double t = 0; int e = 0;
        for (; t < 1500 && !(e & kCleared); t += 0.002) {
            const float h = g.padHeight(), want = aim(g) + h * 0.32f * std::sin((float)t * 1.7f), p = (want - kEdge - h / 2) / (kFieldH - 2 * kEdge - h);
            g.pad += Game::clampf(Game::clampf(p, 0, 1) - g.pad, -0.005f, 0.005f);
            if (g.state == State::Ready || g.active(kGlue)) g.launch(); if ((int)(t * 500) % 100 == 0 && g.shoot()) ++shots;
            g.lives = 3; e = g.tick(0.002f, 440); if (e & kCaught) ++caught[g.latest]; if (g.ballsOn() > most) most = g.ballsOn();
            for (const Ball& b : g.ball) { if (!b.on) continue;
                if (b.x < kEdge + kR - 0.1f || b.y < kEdge + kR - 0.1f || b.y > kFieldH - kEdge - kR + 0.1f) ++outside;
                if (std::fabs(b.dx * b.dx + b.dy * b.dy - 1) > 0.02f) ++notUnit;
                int c = (int)std::floor((b.x - kCellX) / kCellW), r = (int)std::floor((b.y - kEdge) / kCellH);
                if (c >= 0 && c < kCols && r >= 0 && r < breakout::kRows && g.cell[r * kCols + c]) ++inside; } }
        if (!(e & kCleared)) { ++unfinished; std::printf("     level %d seed %d: %d blocks left\n", l, seed, g.breakable); } else { ++won; all += t; longest[l - 1] = std::fmax(longest[l - 1], t); }
    }
    CHECK(unfinished == 0, "a robot clears all 8 levels, 24 times each"); std::printf("INFO seconds per level: average %.0f, longest", all / won); for (double d : longest) std::printf(" %.0f", d); std::printf("\n");
    CHECK(outside == 0, "no ball leaves through a wall"); CHECK(inside == 0, "no ball gets into a block (%d)", inside); CHECK(notUnit == 0, "the ball never changes speed by itself (%d)", notUnit);
    bool every = most == 3; for (int c : caught) every = every && c > 0; CHECK(every, "all extras fall and work: BIG %d FAST %d GLUE %d x3 %d SLOW %d LIFE %d LASER %d, up to %d balls", caught[0], caught[1], caught[2], caught[3], caught[4], caught[5], caught[6], most); CHECK(shots > 1000, "the robot shoots (%d times)", shots);
}

int main(int argc, char** argv) {
    bareGame();
    { // single extras
        Game g; g.newGame(); g.launch(); for (Capsule& c : g.cap) c = Capsule(); float c0 = g.padCentre();
        auto give = [&](int k) { g.cap[k].on = true; g.cap[k].x = 910; g.cap[k].y = g.padCentre(); g.tick(0.002f, 0); };
        give(kBig); CHECK(g.padHeight() == kBigH && std::fabs(g.padCentre() - c0) < 1, "BIG: larger paddle, same place"); for (int i = 0; i < 10100; ++i) g.tick(0.002f, 0); CHECK(g.padHeight() == kPadH && std::fabs(g.padCentre() - c0) < 1, "BIG ends after 20 s");
        g.pad = 1; give(kBig); CHECK(g.padCentre() + kBigH / 2 <= kFieldH - kEdge + 0.1f, "BIG at the wall stays inside");
        give(kLife); CHECK(g.lives == 4, "LIFE: one more"); give(kThree); CHECK(g.ballsOn() == 3, "x3: three balls");
        give(kGlue); g.pad = 0.5f; for (Ball& b : g.ball) b.on = false; g.ball[0] = Ball(); g.ball[0].on = true; g.ball[0].x = 900; g.ball[0].y = g.padCentre() + 20; g.ball[0].dx = 1; for (int i = 0; i < 100; ++i) g.tick(0.002f, 440);
        CHECK(g.ball[0].stuck, "GLUE: the ball sticks"); float y = g.ball[0].y; g.pad = 0.6f; g.tick(0.002f, 440); CHECK(g.ball[0].y > y + 10, "... and moves with the paddle"); g.launch(); for (int i = 0; i < 50; ++i) g.tick(0.002f, 440); CHECK(g.ball[0].x < 900 && !g.ball[0].stuck, "... until a pad lets it go");
        give(kSlow); float x = g.ball[0].x; g.tick(0.002f, 440); float slow = x - g.ball[0].x; g.left[kSlow] = 0; x = g.ball[0].x; g.tick(0.002f, 440); CHECK(slow < 0.65f * (x - g.ball[0].x), "SLOW: slower ball"); }

    { // the laser
        Game g; g.newGame(); g.launch(); for (uint8_t& c : g.cell) c = kEmpty; g.breakable = 50; g.pad = 0.5f; for (Ball& b : g.ball) b = Ball(); g.ball[0].on = true; g.ball[0].x = 700; g.ball[0].y = 260;
        const int up = (int)((g.padCentre() - kPadH / 2 + kGun - kEdge) / kCellH), down = (int)((g.padCentre() + kPadH / 2 - kGun - kEdge) / kCellH);
        auto fly = [&](double s) { int e = 0; for (int i = 0; i < s * 500; ++i) { e |= g.tick(0.002f, 0); for (Capsule& c : g.cap) c = Capsule(); } return e; };
        CHECK(!g.shoot(), "LASER: nothing to shoot without it"); g.cap[kLaser].on = true; g.cap[kLaser].x = 910; g.cap[kLaser].y = g.padCentre(); g.tick(0.002f, 0); CHECK(g.active(kLaser) && g.shownExtra() == kLaser, "caught: it works");
        g.cell[up * kCols + 3] = 2; g.cell[up * kCols + 1] = 3; g.cell[down * kCols + 5] = kSilver; int s0 = g.score; CHECK(g.shoot(), "a pad shoots"); int e = fly(1);
        CHECK((e & kBlock) && (e & kHard) && !g.cell[up * kCols + 3] && g.cell[up * kCols + 1] == 3 && g.cell[down * kCols + 5] == kCracked && g.score == s0 + 70 + 50, "one block for each beam, silver cracks"); g.shoot(); fly(1); CHECK(!g.cell[down * kCols + 5] && !g.cell[up * kCols + 1], "the second shot breaks it");
        g.cell[up * kCols + 3] = kGold; g.shoot(); fly(1); CHECK(g.cell[up * kCols + 3] == kGold, "gold stays"); int n = 0; for (int i = 0; i < 6; ++i) n += g.shoot(); CHECK(n == kShots, "three pairs in the air at most"); fly(1); CHECK(g.shoot(), "then the next one"); fly(10); CHECK(!g.active(kLaser) && !g.shoot(), "ends after 10 s");
        g.left[kLaser] = 5; g.breakable = 1; g.cell[down * kCols + 2] = 1; g.shoot(); e = fly(1); CHECK((e & kCleared) && g.state == State::Clear, "a beam can clear the level"); bool off = true; for (const Shot& s : g.shot) off = off && !s.on[0] && !s.on[1]; CHECK(off, "no beam is left over");
        g.newGame(); g.launch(); g.left[kLaser] = g.left[kGlue] = 5; g.ball[0].stuck = true; g.launch(); CHECK(g.shoot() && !g.ball[0].stuck, "one pad lets the ball go and shoots"); g.shot[0].on[0] = true; g.ball[0].x = 2000; g.tick(0.002f, 440); CHECK(g.state == State::Ready && !g.active(kLaser) && !g.shot[0].on[0], "a lost ball ends the laser"); }

    AEffect* e = VSTPluginMain(host);
    const int B = 64; std::vector<float> l(B), r(B); float* out[2] = { l.data(), r.data() };
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f); e->dispatcher(e, effSetBlockSize, 0, B, nullptr, 0); e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    double peak = 0; long mostPerBlock = 0;
    auto run = [&](double sec) { for (long k = 0; k < (long)(sec * 44100 / B); ++k) { long c = calls; e->processReplacing(e, nullptr, out, B); mostPerBlock = std::max(mostPerBlock, calls - c); for (int i = 0; i < B; ++i) peak = std::fmax(peak, std::fmax(std::fabs(l[i]), std::fabs(r[i]))); } };
    auto P = [&](int i) { return e->getParameter(e, i); };
    auto plain = [&](int i, float max) { return (int)std::lround(P(i) * max); };
    auto midi = [&](int a, int b, int c) { VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.midiData[0] = (char)a; m.midiData[1] = (char)b; m.midiData[2] = (char)c; VstEvents ev{}; ev.numEvents = 1; ev.events[0] = (VstEvent*)&m; e->dispatcher(e, effProcessEvents, 0, 0, &ev, 0); };
    auto msg = [&] { return plain(kBoMessage, kNumBoMessages - 1); };
    auto dump = [&](const char* n) { if (argc < 2) return; FILE* f = std::fopen((std::string(argv[1]) + n + ".txt").c_str(), "w"); if (!f) return; for (int i = 0; i < kNumParams; ++i) std::fprintf(f, "%.6f\n", P(i)); std::fclose(f); };
    run(1); CHECK(msg() == kBoTap && P(kBoRun) == 0, "fresh: Scope Tennis has the pads, BREAK BEAT BOX says TAP START");
    midi(0x90, 40, 90); run(0.2); CHECK(P(kRun) == 1 && P(kBoRun) == 0, "a pad starts Scope Tennis");
    e->setParameter(e, kBoPaddle, 0.55f); run(0.2); CHECK(std::lround(P(kGame) * 5) == 1 && P(kRun) == 0 && msg() == kBoStart, "moving the Break Beat Box paddle: Scope Tennis pauses, HIT ANY PAD"); CHECK(P(kMessage) == 1, "Scope Tennis page says TAP START"); dump("start");
    long c0 = calls; run(3); CHECK(calls == c0, "waiting: nothing sent to the host (%ld)", calls - c0);
    for (int n = 36; n < 52; ++n) { e->setParameter(e, kBoRun, 0); run(0.1); midi(0x99, n, 100); run(0.1); if (P(kBoRun) != 1) { CHECK(false, "pad note %d does not start", n); } }
    CHECK(P(kBoRun) == 1 && msg() == kBoNone && P(kRun) == 0, "each of the 16 pads starts Break Beat Box");
    e->setParameter(e, kBoRun, 0); run(0.1); float x = P(kBoBall0); run(1); CHECK(P(kBoBall0) == x && msg() == kBoPause, "START button: pause, ball stands"); dump("pause"); midi(0x90, 40, 90); run(0.3); CHECK(P(kBoBall0) != x, "a pad goes on");

    // the robot plays with the knob; the field on the screen must match
    e->setParameter(e, kGear, 0); c0 = calls; mostPerBlock = 0; double sec = 0; bool synced = true, laser = false, beams = false, wrongField = false; long worst = 0, second = calls; int ticks = 0; bool three = false, extra = false, big = false, glue = false; int best = 0, lives = 3, lost = 0, level = 1; float yMax = 0;
    const int parked = plain(kBoBall0, 1000); (void)parked;
    while (sec < 1200 && !(msg() == kBoOver)) {
        float t = 1e9f, y = 0.5f; for (int b = 0; b < 3; ++b) { float bx = P(kBoBall0 + 2 * b), by = P(kBoBall0 + 2 * b + 1); if (bx > 0.86f) continue; if (0.86f - bx < t) { t = 0.86f - bx; y = by; } }
        const float h = P(kBoSize) > 0.5f ? kBigH : kPadH, up = (13 + y * 494 - 15 - h / 2) / (490 - h) + 0.12f * std::sin((float)sec * 2);
        if (sec < 700) e->setParameter(e, kBoPaddle, Game::clampf(up, 0, 1));           // later it gives up
        run(0.025); sec += 0.025; if (++ticks % 40 == 0) { worst = std::max(worst, calls - second); second = calls; } if (P(kBoLaser) > 0.5f && ticks % 6 == 0) midi(0x90, 45, 100); if (P(kBoLaser) > 0.5f && !laser) { laser = true; CHECK(plain(kBoShown, kNumExtras) == kLaser + 1, "the field EXTRAS shows the laser"); } { int b = 0; for (int i = 0; i < kShots; ++i) b += (P(kBoShot0 + 5 * i + 3) > 0.5f && P(kBoShot0 + 5 * i) < 0.7f) ; if (b > 1 && !beams && plain(kBoLevel, 98) > 0) { beams = true; dump("laser"); } } if (msg() != kBoClear && plain(kBoField, 7) != plain(kBoLevel, 98) % 8) wrongField = true;
        if (P(kBoRun) == 0 || P(kBoGlue) > 0.5f) midi(0x90, 45, 100);
        int on = 0; for (int b = 0; b < 3; ++b) on += P(kBoBall0 + 2 * b) < 0.99f; if (on == 3 && !three) { three = true; dump("three"); } if (P(kBoExtra) > 0) extra = true;
        if (P(kBoSize) > 0.5f && !big) { big = true; run(0.05); dump("big"); } if (P(kBoGlue) > 0.5f && !glue) { glue = true; run(0.05); dump("glue"); }
        const int now = plain(kBoLives, kMaxLives); if (now < lives) ++lost; lives = now; level = std::max(level, 1 + plain(kBoLevel, 98)); best = std::max(best, plain(kBoScore, 999999)); yMax = std::fmax(yMax, P(kBoTime));
        for (int i = kBoScore; i < kNumParams; ++i) if (calls > c0 && shown[i] != 0 && shown[i] != P(i)) synced = false;
    }
    std::printf("INFO %.0f s played, level %d, %d points, %d balls lost; %.0f messages a second, at most %ld in one block; peak %.2f\n", sec, level, best, lost, (calls - c0) / sec, mostPerBlock, peak);
    CHECK(synced, "host knows every shown value"); CHECK(three && extra && big && glue, "extras seen on the page"); CHECK(laser && beams, "laser and its beams seen"); CHECK(!wrongField, "each level has its background"); std::printf("INFO worst second: %ld messages\n", worst); CHECK(worst < 510, "not too many messages"); CHECK(level > 1, "next level reached"); CHECK(msg() == kBoOver && lives == 0 && P(kBoRun) == 0, "without a player: GAME OVER"); CHECK(peak > 0.05 && peak <= 0.9, "sounds, no clipping"); dump("over");
    CHECK(plain(kBoBest, 999999) == best && best > 0, "best score kept: %d", best); char text[64] = {}; e->dispatcher(e, effGetParamDisplay, kBoBest, 0, text, 0); CHECK(std::strlen(text) == 6, "shown as %s", text);
    run(1); midi(0x90, 45, 100); run(1.5); CHECK(P(kBoRun) == 1 && plain(kBoLives, kMaxLives) == 3 && plain(kBoLevel, 98) == 0, "a pad starts the next game"); run(0.3);
    int wrong = 0; for (int i = 0; i < kCells; ++i) if ((plain(kBoCell0 + i, kBurst + 1) != 0) != (breakout::level(1)[i] != '.')) ++wrong; CHECK(wrong <= 3, "level 1 is back on the screen (%d differ)", wrong);
    // strip, faster paddle, state, programs
    e->setParameter(e, kBoPaddle, 0.2f); run(0.1); float p0 = P(kBoPaddle), l0 = P(kLeft); for (int i = 0; i <= 15; ++i) { int b = 3000 + i * 640; midi(0xE0, b & 127, b >> 7); run(0.013); } run(0.2); CHECK(P(kBoPaddle) > p0 + 0.3f && P(kLeft) == l0, "the strip moves the Break Beat Box paddle only");
    void* ch; VstIntPtr sz = e->dispatcher(e, effGetChunk, 0, 0, &ch, 0); std::vector<char> st((char*)ch, (char*)ch + sz);
    e->dispatcher(e, effSetChunk, 0, sz, st.data(), 0); run(1); CHECK(P(kBoRun) == 0 && msg() == kBoStart && plain(kBoBest, 999999) == best, "project saved during a game: opens stopped, best score kept");
    { AEffect* f = VSTPluginMain(host); f->dispatcher(f, effSetSampleRate, 0, 0, nullptr, 48000.0f); f->dispatcher(f, effMainsChanged, 0, 1, nullptr, 0); f->dispatcher(f, effSetChunk, 0, sz, st.data(), 0); for (int i = 0; i < 1000; ++i) f->processReplacing(f, nullptr, out, B); CHECK((int)std::lround(f->getParameter(f, kBoBest) * 999999) == best, "best score after loading in a new instance"); f->dispatcher(f, effClose, 0, 0, nullptr, 0); }
    e->dispatcher(e, effSetProgram, 0, 0, nullptr, 0); run(1); CHECK(P(kGame) == 0 && plain(kBoBest, 999999) == best, "program Scope Tennis: pads play Scope Tennis, best score kept"); e->dispatcher(e, effSetProgram, 0, 4, nullptr, 0); run(1); CHECK(std::lround(P(kGame) * 5) == 1 && msg() == kBoStart, "program Break Beat Box");
    e->setParameter(e, kBoEffects, 0); midi(0x90, 45, 100); run(2); bool off = true; for (int i = 0; i < kNumDots; ++i) off = off && P(kBoDot0 + 2 * i) > 0.99f; CHECK(off, "Effects off: no trail");
    e->dispatcher(e, effClose, 0, 0, nullptr, 0); std::printf("%d failures\n", fails); return fails;
}
