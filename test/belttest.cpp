// Beat Belt: the rules, how hard it is (a robot with three skills), then through the VST interface: pads, Q-Link, wheels, pictures,
// messages, sound, project. First argument: start of file names for preview values; second: a WAV file with a minute of play.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>
#include <atomic>
#include <fstream>
#include <sstream>
#define private public      // one test puts pads on the stacks
#include "VintageGames.cpp"
#undef private
static long calls = 0; static float shown[kNumParams]; static VstTimeInfo clockInfo{};
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32 i, VstIntPtr, void*, float v) { if (op == audioMasterVersion) return 2400; if (op == audioMasterAutomate) { ++calls; shown[i] = v; } if (op == audioMasterGetTime) return (VstIntPtr)&clockInfo; return 0; }
static_assert(kPage == 403 && kOldStack0 == 510 && kBeBest == 756 && kBeRun == 761 && kBeMessage == 765 && kBeFall == 769 && kBeTile0 == 770 && kBeDrop0 == 790 && kBePile0 == 794 && kBeLife0 == 812 && kBeParty == 816 && kBeMisses == 817 && kBePileRight0 == 819 && kBeNext == 828 && kBeWheel0 == 831 && kBoField == 835 && kNumBeMessages == 5, "change art/belt_skin.py too");
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

// Written apart from the game, so that one checks the other
struct Pile { int c[3][16] = {}, h[3] = {}; };
struct Shape { int n, at[5][2]; };
static const Shape kShapes[3] = { { 4, { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 0, 3 } } }, { 4, { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 } } }, { 5, { { 0, 0 }, { 0, 2 }, { 1, 1 }, { 2, 0 }, { 2, 2 } } } };
template <class F> static void eachWindow(F f) { for (int k = 0; k < 3; ++k) for (int x = 0; x < 3 - (k == 0 ? 0 : k); ++x) for (int y = 0; y < 9; ++y) f(kShapes[k], x, y); }
static int clearPile(Pile& p)               // returns the length of the chain
{
    for (int chain = 0;; ++chain)
    {
        bool dead[3][16] = {}, any = false;
        eachWindow([&](const Shape& s, int x, int y) { int c = 0; for (int i = 0; i < s.n; ++i) { const int q = x + s.at[i][0], h = y + s.at[i][1]; if (h >= p.h[q]) return; const int v = p.c[q][h]; if (v == 5) continue; if (c && c != v) return; c = v; } any = true; for (int i = 0; i < s.n; ++i) dead[x + s.at[i][0]][y + s.at[i][1]] = true; });
        if (!any) return chain;
        for (int s = 0; s < 3; ++s) { int to = 0; for (int y = 0; y < p.h[s]; ++y) if (!dead[s][y]) p.c[s][to++] = p.c[s][y]; for (int y = to; y < 16; ++y) p.c[s][y] = 0; p.h[s] = to; }
    }
}
static float worth(const Pile& p)
{
    float v = 0; for (int s = 0; s < 3; ++s) v -= 0.35f * std::pow((float)p.h[s], 1.6f);
    eachWindow([&](const Shape& s, int x, int y) { int c = 0, have = 0, holes = 0; for (int i = 0; i < s.n; ++i) { const int q = x + s.at[i][0], h = y + s.at[i][1]; if (h >= p.h[q]) { holes += h - p.h[q]; continue; } const int k = p.c[q][h]; if (k != 5) { if (c && c != k) return; c = k; } ++have; } static const float kWorth[6] = { 0, 0, 1.0f, 3.0f, 4.5f, 4.5f }; v += kWorth[have] / (1.0f + 0.5f * (float)holes); });
    return v;
}
static Pile turned(const Pile& p, int by) { Pile q; for (int s = 0; s < 3; ++s) { const int to = (s + by) % 3; q.h[to] = p.h[s]; std::copy(p.c[s], p.c[s] + 16, q.c[to]); } return q; }
struct Plan { int turns = 0, stack = 0; };      // stack 3 = let it fall
static Plan think(const Pile& now, int colour, int left)
{
    Plan best; best.stack = 3; float most = left > 0 ? worth(now) - 2.5f - 12.0f / (float)(left + 1) : -1e6f;
    for (int k = 0; k < 3; ++k)
    {
        Pile base = turned(now, k); const int free = k ? clearPile(base) : 0;       // turning alone can make a figure, too
        for (int s = 0; s < 3; ++s) { Pile p = base; p.c[s][p.h[s]++] = colour; const int chain = clearPile(p) + free; const float v = worth(p) + 4.0f * (float)chain - 0.1f * (float)k - (std::max(p.h[0], std::max(p.h[1], p.h[2])) > 8 ? 100.0f : 0.0f); if (v > most) { most = v; best.turns = k; best.stack = s; } }
    }
    return best;
}

int main(int argc, char** argv)
{
    using belt::kLanes; using belt::kMost; using belt::kStacks;
    // --- rules
    auto fill = [](belt::Game& g, std::initializer_list<std::initializer_list<int>> stacks) { int s = 0; for (const auto& l : stacks) { g.height[s] = 0; for (int c : l) g.pile[s][g.height[s]++] = c; ++s; } };
    auto drop = [](belt::Game& g, int colour, int stack) { while (!g.colour && !g.over) g.tick(0.002f); g.colour = colour; g.lane = 1; g.sled = stack < 3 ? 3 - stack : 5; g.way = 0.999f; int all = 0; for (int i = 0; i < 1500; ++i) { const int e = g.tick(0.002f); if (e & belt::kStarted) break; all |= e; } return all; };
    auto total = [](const belt::Game& g) { return g.height[0] + g.height[1] + g.height[2]; };
    { belt::Game g; g.start(5); g.level = 1; for (int s = 0; s < 3; ++s) drop(g, 1 + s, s); CHECK(g.pile[0][0] == 1 && g.pile[1][0] == 2 && g.pile[2][0] == 3 && g.score == 30, "every stack can be brought under the belt"); }
    { bool ok = true; for (int lane = 0; lane < 4; ++lane) { bool out = false; for (int s = 0; s < 3; ++s) { bool in = false; for (int q = 0; q < belt::kPlaces; ++q) { belt::Game g; g.sled = q; in |= g.laneOf(s) == lane; } ok &= in; } for (int q = 0; q < belt::kPlaces; ++q) out |= lane + 2 - q < 0 || lane + 2 - q > 2; ok &= out; } CHECK(ok, "every stack reaches every belt, and the sled can get out of the way everywhere"); }
    { belt::Game g; g.start(5); fill(g, { { 1, 1, 1 }, {}, {} }); const int e = drop(g, 1, 0); CHECK((e & belt::kSet) && !total(g) && g.score == 110 && g.life[0] > belt::kLife - 3, "four on top of each other (%d points)", g.score); }
    { belt::Game g; g.start(5); fill(g, { { 3 }, { 2, 2 }, { 2 } }); const int e = drop(g, 2, 2); CHECK((e & belt::kSet) && total(g) == 1 && g.score == 110, "a square"); }
    { belt::Game g; g.start(5); fill(g, { { 2, 1, 2 }, { 1, 2, 3 }, { 2, 3 } }); const int e = drop(g, 2, 2); CHECK((e & belt::kSet) && total(g) == 4 && g.score == 260, "an X of five (%d points, %d pads stay)", g.score, total(g)); }
    { belt::Game g; g.start(5); fill(g, { { 1, 5, 1 }, {}, {} }); const int e = drop(g, 1, 0); CHECK((e & belt::kSet) && !total(g), "the joker fits"); belt::Game h; h.start(5); fill(h, { { 1, 5, 2 }, {}, {} }); CHECK(!(drop(h, 5, 0) & belt::kSet), "but it does not join two colours"); }
    { belt::Game g; g.start(5); fill(g, { { 3, 1, 1, 1 }, { 3, 3 }, {} }); g.pile[0][4] = 3; g.height[0] = 4; g.misses = 2; int e = drop(g, 1, 0); CHECK((e & belt::kSet) && total(g) == 3 && g.misses == 1, "a figure gives one miss back"); }
    { belt::Game g; g.start(5); fill(g, { { 3, 1, 1, 3 }, { 3, 1 }, {} }); const int e = drop(g, 1, 1); CHECK((e & belt::kSet) && total(g) == 3 && g.height[0] == 2 && g.score == 110, "a square between other pads: the rest falls down"); }
    { belt::Game g; g.start(5); fill(g, { { 2, 4, 4, 2, 2, 2 }, { 3, 4 }, {} }); drop(g, 4, 1); CHECK(total(g) == 1 && g.score == 410, "what falls makes the next figure: three times the points (%d)", g.score); }
    { // turning brings two yellow pairs side by side; the square falls away under a green pair that lands on its partner = combo
      belt::Game g; g.start(5); while (!g.colour) g.tick(0.002f); g.way = 0; fill(g, { { 4, 4, 3, 3 }, { 1, 2 }, { 4, 4, 3, 3 } }); g.score = 0; int e = g.turn(); CHECK((e & belt::kSet) && g.score == 200, "turning can make figures, two at once count twice (%d)", g.score); for (int i = 0; i < 400; ++i) e |= g.tick(0.002f); CHECK(total(g) == 2, "both are gone"); }
    { belt::Game g; g.start(5); while (!g.colour) g.tick(0.002f); g.way = 0; fill(g, { { 3, 4, 4, 3 }, { 1, 2 }, { 3, 4, 4, 3 } }); g.score = 0; g.turn(); const int one = g.score; for (int i = 0; i < 500; ++i) g.tick(0.002f); CHECK(one == 100 && g.score == 400 && g.chain == 2 && total(g) == 2, "combo: the second figure counts three times (%d points)", g.score); }
    { belt::Game g; g.start(5); fill(g, { { 1, 2 }, { 3 }, { 4 } }); g.turn(); CHECK(g.pile[1][0] == 1 && g.pile[2][0] == 3 && g.pile[0][0] == 4 && g.height[1] == 2, "turn: every stack one place to the right"); }
    { belt::Game g; g.start(5); for (int i = 0; i < 3; ++i) drop(g, 1, 3); CHECK(!g.over && g.misses == 3, "three misses: still playing"); const int e = drop(g, 1, 3); CHECK(g.over && (e & belt::kLost), "the fourth ends the game"); }
    { belt::Game g; g.start(5); int e = 0; for (int i = 0; i < 9 && !g.over; ++i) { e = drop(g, 1 + i % 2, 0); if (i == 7) CHECK(!g.over, "eight pads: still playing"); } CHECK(g.over && (e & belt::kLost), "nine pads on a stack: over"); }
    { belt::Game g; g.start(9); int wrong = 0, seen = 0, joker = 0, four = 0; for (int i = 0, was = g.next; i < 60000; ++i) { g.height[0] = g.height[1] = g.height[2] = 0; g.misses = 0; if (g.tick(0.01f) & belt::kStarted) { wrong += g.colour != was; was = g.next; ++seen; joker += was == belt::kJoker; four += was == 3 && g.pads < 39; } } CHECK(seen > 300 && !wrong && joker > 10 && !four, "what NEXT shows comes next (%d pads, %d jokers)", seen, joker); }
    // --- how hard: a robot that sometimes chooses anything
    for (int skill = 0; skill < 3; ++skill)
    {
        static const float kSlip[3] = { 0.30f, 0.12f, 0.03f }; static const char* const kName[3] = { "beginner", "player", "expert" };
        std::vector<float> secs; double pads = 0, figures = 0, playing = 0, ticks = 0, party = 0, combos = 0, missed = 0; bool same = true; uint32_t rnd = 77; auto random = [&] { rnd = rnd * 1664525u + 1013904223u; return (float)(rnd >> 8) / 16777216.0f; };
        for (int n = 0; n < 40; ++n)
        {
            belt::Game g; g.start(1000u + 77u * (uint32_t)n); float t = 0; bool begun = false;
            while (!g.over && t < 1500)
            {
                const int e = begun ? belt::kStarted : g.tick(0.01f); begun = false; t += 0.01f; for (float l : g.life) playing += l > 0; party += g.full(); ++ticks; missed += (e & belt::kMissed) != 0;
                if ((e & belt::kSet) && g.chain == 2) ++combos;
                if (!(e & belt::kStarted)) continue;
                Pile p; for (int s = 0; s < 3; ++s) { p.h[s] = g.height[s]; std::copy(g.pile[s], g.pile[s] + kMost, p.c[s]); }
                Plan q = think(p, g.colour, belt::kMayMiss - g.misses); if (random() < kSlip[skill]) { q.turns = 0; q.stack = (int)(random() * 4); }
                const int colour = g.colour; for (int k = 0; k < q.turns; ++k) { g.turn(); p = turned(p, 1); clearPile(p); while (g.way < 0.5f && g.dead[0][0] + g.dead[1][0] + g.dead[2][0] >= 0) { bool busy = false; for (auto& s : g.dead) for (bool d : s) busy |= d; if (!busy) break; g.tick(0.01f); t += 0.01f; } }
                g.sled = q.stack < 3 ? g.lane + 2 - q.stack : (g.lane < 2 ? 5 : 0);
                if (q.stack < 3) { p.c[q.stack][p.h[q.stack]++] = colour; if (p.h[q.stack] <= 8) { clearPile(p); int guard = 0; while (!g.over && guard++ < 2000) { const int f = g.tick(0.01f); t += 0.01f; for (float l : g.life) playing += l > 0; party += g.full(); ++ticks; if ((f & belt::kSet) && g.chain == 2) ++combos; if (f & belt::kStarted) { begun = true; break; } if (!g.colour) { bool busy = false; for (auto& s : g.dead) for (bool d : s) busy |= d; if (!busy) break; } } for (int s = 0; s < 3; ++s) if (!g.over && p.h[s] != g.height[s]) same = false; } }
            }
            secs.push_back(t); figures += g.figures; pads += g.pads;
        }
        std::sort(secs.begin(), secs.end());
        std::printf("INFO %-8s a game lasts %.0f s (%.0f to %.0f), %.0f pads, a figure every %.1f pads, %.1f combos a game, %.1f instruments play, all four %.0f %% of the time\n", kName[skill], secs[20], secs[4], secs[36], pads / 40, pads / figures, combos / 40, playing / ticks, 100 * party / ticks);
        CHECK(same, "%s: the stacks are as calculated apart from the game", kName[skill]);
    }
    // --- the plugin
    AEffect* e = VSTPluginMain(host); const int B = 64; std::vector<float> l(B), r(B); float* out[2] = { l.data(), r.data() }; clockInfo.tempo = 120; std::vector<int16_t> pcm; bool record = false;
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f); e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    double peak = 0, energy = 0; long blockMax = 0;
    auto run = [&](double sec) { for (long k = 0; k < std::max(1L, (long)(sec * 44100 / B)); ++k) { long c = calls; e->processReplacing(e, nullptr, out, B); blockMax = std::max(blockMax, calls - c); for (int i = 0; i < B; ++i) { peak = std::fmax(peak, std::fabs(l[i])); energy += l[i] * l[i]; if (record) { pcm.push_back((int16_t)(l[i] * 32000)); pcm.push_back((int16_t)(r[i] * 32000)); } } } };
    auto P = [&](int i) { return e->getParameter(e, i); }; auto set = [&](int i, float v) { e->setParameter(e, i, v); }; auto plain = [&](int i, int max) { return (int)std::lround(P(i) * max); };
    auto midi = [&](int a, int b, int c) { VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.midiData[0] = (char)a; m.midiData[1] = (char)b; m.midiData[2] = (char)c; VstEvents ev{}; ev.numEvents = 1; ev.events[0] = (VstEvent*)&m; e->dispatcher(e, effProcessEvents, 0, 0, &ev, 0); };
    auto hit = [&](int n) { midi(0x90, n, 100); run(0.03); midi(0x80, n, 0); run(0.01); }; auto msg = [&] { return plain(kBeMessage, kNumBeMessages - 1); };
    auto dump = [&](const std::string& n) { if (argc < 2) return; FILE* f = std::fopen((std::string(argv[1]) + n + ".txt").c_str(), "w"); if (!f) return; for (int i = 0; i < kNumParams; ++i) std::fprintf(f, "%.6f\n", P(i)); std::fclose(f); };
    auto onBelt = [&](int lane) { const int v = plain(kBeTile0 + lane, 5 * kPadSizes); return v ? 1 + (v - 1) / kPadSizes : 0; };
    auto pile = [&](int s, int y) { return plain((s < 2 ? kBePile0 + s * kMost : (int)kBePileRight0) + y, belt::kWhite); };
    auto rolling = [&](int& lane) { for (int q = 0; q < kLanes; ++q) if (onBelt(q)) { lane = q; return onBelt(q); } return 0; };
    set(kHelpSeen, 1); run(1); set(kPage, 4 / 6.0f); run(0.3); CHECK(msg() == kBeGo && P(kGame) == 0.6f, "Beat Belt waits"); dump("bwait"); long c0 = calls; run(2); CHECK(calls == c0, "and is quiet");
    hit(60); run(0.1); CHECK(P(kBeRun) == 1 && msg() == kBeNone && P(kPiLearn) == 0, "any pad starts, no pads to learn");
    { int lane = 0, n = 0; run(0.2); for (int q = 0; q < 4; ++q) n += onBelt(q) > 0; CHECK(rolling(lane) > 0 && n == 1, "one pad rolls"); }
    auto at = [&] { return P(kBeSledX); };
    set(kKnob0, 1.0f); run(0.6); CHECK(at() == 1, "Q-Link 1 to the right: right end (%.2f)", at()); set(kKnob0, 0.0f); run(0.6); CHECK(at() == 0, "to the left: left end (%.2f)", at());
    midi(0xB0, 1, 127); run(0.6); CHECK(at() == 1, "mod wheel: right end"); midi(0xB0, 1, 0); run(0.6); CHECK(at() == 0, "left end"); { const float a = at(); for (int i = 0; i < 60; ++i) { const int v = 3000 + i * 160; midi(0xE0, v & 127, v >> 7); run(0.012); } CHECK(at() > a + 0.2f, "strip: the sled follows the finger (%.2f)", at()); midi(0xE0, 0, 64); }
    if (P(kBeRun) != 1) { run(1.5); hit(60); }
    std::array<bool, kGearSteps> gearsSeen{};
    { bool jump = false; float last = P(kBeSide); int trips = 0, sizes = 0, look = 0; for (int i = 0; i < 350 && P(kBeRun) == 1; ++i) { run(0.01); const float s = P(kBeSide), d = s - last; if (d < 0) ++trips; else if (d > 0.06f) jump = true; if (std::fabs(P(kBeDown) + s - 1.0f) > 0.002f) jump = true; gearsSeen[plain(kBeGears, kGearSteps - 1)] = true; last = s; int v = 0; for (int q = 0; q < 4; ++q) v += plain(kBeTile0 + q, 5 * kPadSizes); if (v != look) { look = v; ++sizes; } } CHECK(trips >= 1 && !jump && sizes > 10, "the pad rolls evenly and grows"); }
    CHECK(std::count(gearsSeen.begin(), gearsSeen.end(), true) == kGearSteps, "the big gears turn through all pictures");
    set(kBeRun, 0); run(3); set(kBeRun, 1); run(0.1);
    set(kBeRun, 0); run(0.2); CHECK(msg() == kBePause, "START: pause"); run(4); energy = 0; c0 = calls; run(1); CHECK(energy < 1e-3 && calls == c0, "pause is silent, nothing moves"); hit(99); CHECK(P(kBeRun) == 1, "a pad goes on");
    // --- the robot sees the screen only, turns the Q-Link and hits pads
    calls = 0; blockMax = 0; peak = 0; std::fill(shown, shown + kNumParams, 0.0f); bool synced = true, dumped = false; long worst = 0, mark = 0, in = 0; int promised = 0, badNext = 0, badWheel = 0, blink = 0, lampWas = 0, games = 0, most = 0, film = 0, white = 0, lit = 0, party = 0, combo = 0, lost = 0; double sec = 0, wait = 0; record = argc > 2;
    uint32_t rnd = 3; auto random = [&] { rnd = rnd * 1664525u + 1013904223u; return (float)(rnd >> 8) / 16777216.0f; }; Plan plan; int seen = -1, lane = 0, place = 3;
    auto look = [&] { Pile p; for (int s = 0; s < 3; ++s) for (int y = 0; y < kMost; ++y) if (pile(s, y)) p.c[s][p.h[s]++] = pile(s, y); return p; };
    while (sec < 420 && games < 4)
    {
        if (P(kBeRun) != 1) { run(0.1); most = std::max(most, plain(kBeScore, kBeMost)); ++games; if (games == 1) { run(0.5); CHECK(msg() == kBeOver, "GAME OVER"); dump("bover"); } run(1.5); sec += 2; if (games >= 4) break; hit(50); seen = -1; }
        const int pads = plain(kBeRows, 9999), colour = rolling(lane);
        if (colour && pads != seen) { if (promised && seen >= 0 && pads == seen + 1 && colour != promised) ++badNext; promised = plain(kBeNext, 5); seen = pads; plan = think(look(), colour, belt::kMayMiss - plain(kBeMisses, 4)); if (random() < 0.06f) plan.stack = (int)(random() * 4); wait = 0.25; place = plan.stack < 3 ? lane + 2 - plan.stack : (lane < 2 ? 5 : 0); }
        if (wait > 0) wait -= 0.02; else { if (plan.turns > 0) { midi(0x90, 50, 100); midi(0x80, 50, 0); --plan.turns; wait = 0.14; } const float d = (float)place * 0.2f - P(kBeSledX); if (std::fabs(d) > 0.05f) set(kKnob0, mpc::clamp(P(kKnob0) + mpc::clamp(d * 0.15f, -0.03f, 0.03f), 0.0f, 1.0f)); }
        run(0.02); sec += 0.02; if (++in % 50 == 0) { worst = std::max(worst, calls - mark); mark = calls; }
        { const int l = plain(kBeLamps, 4), m = plain(kBeMisses, 4); if (P(kBeRun) == 1 && m < 4 && l != m && !(m == 3 && l == 4)) ++badWheel; blink += l == 4 && lampWas == 3; lampWas = l; for (int c = 0; c < 4; ++c) if (P(kBeLife0 + c) > 0 && P(kBeWheel0 + c) == 0) ++badWheel; }
        int h = 0; for (int s = 0; s < 3; ++s) for (int y = 0; y < kMost; ++y) { white += pile(s, y) == belt::kWhite; h += pile(s, y) > 0; } lit = 0; for (int c = 0; c < 4; ++c) lit += P(kBeLife0 + c) > 0; party += P(kBeParty) > 0.5f; most = std::max(most, plain(kBeScore, kBeMost)); lost = std::max(lost, plain(kBeMisses, 4));
        if (P(kBeCombo) > 0 && combo++ == 5) dump("bcombo");
        if (!dumped && lit >= 2 && h >= 7 && P(kBeSide) > 0.45f && P(kBeSide) < 0.8f && rolling(lane)) { dumped = true; dump("bplay"); }
        if (argc > 1 && sec > 20 && film < 180 && in % 4 == 0) { char n[16]; std::snprintf(n, sizeof n, "bfilm%03d", film++); dump(n); }
        for (int i = kBeBest; i < kNumParams; ++i) if (shown[i] != 0 && shown[i] != P(i)) synced = false;
        if (sec > 75) record = false;
    }
    { belt::Game& g = static_cast<VintageGames*>(static_cast<mpc::Plugin*>(e->object))->be_; if (P(kBeRun) != 1) { run(1.5); most = std::max(most, plain(kBeScore, kBeMost)); hit(50); } g.misses = 0; run(0.3); most = std::max(most, plain(kBeScore, kBeMost)); g.misses = 0; g.height[0] = g.height[1] = g.height[2] = 0; const int a[4] = { 3, 4, 4, 3 }; for (int s : { 0, 2 }) { std::copy(a, a + 4, g.pile[s]); g.height[s] = 4; } g.way = 0; hit(50); run(0.55); CHECK(P(kBeCombo) > 0, "COMBO x 3 on the screen"); dump("bcombo"); run(2); CHECK(P(kBeCombo) == 0, "and gone again"); most = std::max(most, plain(kBeScore, kBeMost)); }
    std::printf("INFO %.0f s, %d games over, best %d, %.0f messages a second (worst second %ld), at most %ld in one block, peak %.2f, all four %d, combos seen %d, misses up to %d\n", sec, games, most, calls / sec, worst, blockMax, peak, party, combo, lost);
    CHECK(!badNext, "NEXT on the screen is always right (%d wrong)", badNext); CHECK(badWheel < 3, "gears and lamps fit to the game (%d)", badWheel); CHECK(blink > 0, "the red lamp blinks before the last miss (%d)", blink); CHECK(white > 5, "figures flash"); CHECK(dumped, "instruments play"); CHECK(synced, "the host knows every value"); CHECK(worst < 330, "not too many messages"); CHECK(peak > 0.05 && peak < 0.99, "sounds heard, no clipping (%.2f)", peak); CHECK(plain(kBeBest, kBeMost) == most, "best score (%d, seen %d)", plain(kBeBest, kBeMost), most);
    // --- track, menu, project
    { char t[64] = {}; set(kBeBeatVol, 0); e->dispatcher(e, effGetParamDisplay, kBeBeatVol, 0, t, 0); CHECK(std::string(t) == "OFF", "Beat Volume down: OFF"); set(kBeBeatVol, 0.75f); run(0.1); }
    set(kBeRun, 0); run(7); energy = 0; run(0.5); CHECK(energy < 1e-3, "pause: silent"); set(kBeStyle, 1); run(1); CHECK(energy > 1, "style turned in the pause: the track for a moment"); run(6); energy = 0; run(0.5); CHECK(energy < 1e-3, "then silent"); set(kPage, 1); run(1); CHECK(energy < 1e-3 && P(kPiRun) == 0, "Pinball opens: silent"); set(kPage, 4 / 6.0f); run(1); CHECK(energy < 1e-3 && msg() >= kBePause, "back: still paused");
    run(1); set(kBeRun, 1); run(0.2); set(kPage, 0); run(0.2); CHECK(P(kBeRun) == 0, "MENU pauses"); hit(50); run(0.2); CHECK(P(kPage) == 4 / 6.0f && P(kBeRun) == 1, "a pad goes back into the game");
    void* ch; VstIntPtr sz = e->dispatcher(e, effGetChunk, 0, 0, &ch, 0); std::vector<char> st((char*)ch, (char*)ch + sz); AEffect* f = VSTPluginMain(host); f->dispatcher(f, effSetSampleRate, 0, 0, nullptr, 48000.0f); f->dispatcher(f, effMainsChanged, 0, 1, nullptr, 0); f->dispatcher(f, effSetChunk, 0, sz, st.data(), 0); for (int i = 0; i < 2500; ++i) f->processReplacing(f, nullptr, out, B);
    float left = 0; for (int i = kBeTile0; i <= kBeEnd; ++i) left += f->getParameter(f, i); CHECK(std::lround(f->getParameter(f, kBeBest) * kBeMost) == most && f->getParameter(f, kBeRun) == 0 && left == 0, "project opened again: best score kept, stopped, field empty"); f->dispatcher(f, effClose, 0, 0, nullptr, 0);
    e->dispatcher(e, effSetProgram, 0, 8, nullptr, 0); run(1); CHECK(P(kPage) == 4 / 6.0f, "program Beat Belt");
    if (argc > 2 && !pcm.empty()) { const uint32_t bytes = (uint32_t)pcm.size() * 2, rate = 44100, per = rate * 4, all = bytes + 36, sixteen = 16; const uint16_t one = 1, two = 2, four = 4, bits = 16; FILE* w = std::fopen(argv[2], "wb"); if (w) { std::fwrite("RIFF", 1, 4, w); std::fwrite(&all, 4, 1, w); std::fwrite("WAVEfmt ", 1, 8, w); std::fwrite(&sixteen, 4, 1, w); std::fwrite(&one, 2, 1, w); std::fwrite(&two, 2, 1, w); std::fwrite(&rate, 4, 1, w); std::fwrite(&per, 4, 1, w); std::fwrite(&four, 2, 1, w); std::fwrite(&bits, 2, 1, w); std::fwrite("data", 1, 4, w); std::fwrite(&bytes, 4, 1, w); std::fwrite(pcm.data(), 2, pcm.size(), w); std::fclose(w); } }
    e->dispatcher(e, effClose, 0, 0, nullptr, 0); std::printf("%d failures\n", fails); return fails;
}
