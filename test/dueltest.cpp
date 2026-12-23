// Break Beat Box Duo through the VST interface. An argument is the start of file names for preview values.
#include "VintageGames.cpp"
#include <cstring>
static long calls = 0; static float shown[kNumParams];
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32 i, VstIntPtr, void*, float v) { if (op == audioMasterVersion) return 2400; if (op == audioMasterAutomate) { ++calls; shown[i] = v; } return 0; }
static_assert(kDuSource0 == 303 && kDuKnob0 == 308 && kDuRun == 318 && kDuPad0 == 325 && kDuBall0 == 329 && kDuCell0 == 353 && kPage == 403 && kNumDuMessages == 8 && kDeHalf == 251, "change art/duel_skin.py too");
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
int main(int argc, char** argv) {
    AEffect* e = VSTPluginMain(host); const int B = 64; std::vector<float> l(B), r(B); float* out[2] = { l.data(), r.data() };
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f); e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    double peak = 0, energy = 0; long blockMax = 0;
    auto run = [&](double sec) { for (long k = 0; k < (long)(sec * 44100 / B); ++k) { long c = calls; e->processReplacing(e, nullptr, out, B); blockMax = std::max(blockMax, calls - c); for (int i = 0; i < B; ++i) { peak = std::fmax(peak, std::fmax(std::fabs(l[i]), std::fabs(r[i]))); energy += l[i] * l[i]; } } };
    auto P = [&](int i) { return e->getParameter(e, i); }; auto plain = [&](int i, int max) { return (int)std::lround(P(i) * max); };
    auto midi = [&](int a, int b, int c) { VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.midiData[0] = (char)a; m.midiData[1] = (char)b; m.midiData[2] = (char)c; VstEvents ev{}; ev.numEvents = 1; ev.events[0] = (VstEvent*)&m; e->dispatcher(e, effProcessEvents, 0, 0, &ev, 0); };
    auto msg = [&] { return plain(kDuMessage, kNumDuMessages - 1); }; auto src = [&](int p) { return plain(kDuSource0 + p, kNumSources - 1); };
    auto dump = [&](const char* n) { if (argc < 2) return; FILE* f = std::fopen((std::string(argv[1]) + n + ".txt").c_str(), "w"); if (!f) return; for (int i = 0; i < kNumParams; ++i) std::fprintf(f, "%.6f\n", P(i)); std::fclose(f); };
    auto turn = [&](int k, float to) { const float from = P(kDuKnob0 + k); for (int i = 1; i <= 10; ++i) { e->setParameter(e, kDuKnob0 + k, from + (to - from) * i / 10); run(0.01); } };
    auto bend = [&](int v) { v += 8192; midi(0xE0, v & 127, v >> 7); };
    run(1); CHECK(msg() == kDuTap, "fresh: TAP START"); long c0 = calls; run(2); CHECK(calls == c0, "waiting: nothing sent");
    turn(6, 0.8f); CHECK(plain(kGame, 5) == 0, "a knob that nobody uses does not take over");
    // choosing controls
    e->setParameter(e, kDuAsk0 + 1, 1); run(0.1); CHECK(msg() == kDuAsks + 1 && plain(kGame, 5) == 4, "tap on PLAYER 2: waits for a control"); dump("wask"); c0 = calls; run(1); CHECK(calls == c0, "and sends nothing meanwhile");
    midi(0x90, 40, 100); run(0.1); CHECK(P(kDuRun) == 0 && msg() == kDuAsks + 1, "a pad is not a control"); e->setParameter(e, kDuKnob0 + 5, P(kDuKnob0 + 5) + 0.005f); run(0.1); CHECK(P(kDuAsk0 + 1) == 1, "a knob that only trembles does not count");
    turn(6, 0.3f); run(0.1); CHECK(src(1) == 6 && src(0) == 0 && P(kDuAsk0 + 1) == 0 && msg() == kDuStart, "Q-Link 7 turned: chosen");
    e->setParameter(e, kDuAsk0 + 1, 1); run(0.1); for (int v = 20; v < 60; v += 4) { midi(0xB0, 1, v); run(0.01); } run(0.1); CHECK(src(1) == kFromMod, "mod wheel moved: chosen");
    e->setParameter(e, kDuAsk0, 1); run(0.1); for (int v = 60; v < 90; v += 4) { midi(0xB0, 1, v); run(0.01); } run(0.1); CHECK(src(0) == kFromMod && src(1) == 0, "player 1 takes the mod wheel: they swap");
    e->setParameter(e, kDuAsk0 + 1, 1); run(0.1); for (int v = 1000; v < 5000; v += 400) { bend(v); run(0.013); } bend(0); run(0.1); CHECK(src(1) == kFromBend, "touch strip stroked: chosen");
    e->setParameter(e, kDuAsk0, 1); run(0.1); turn(8, 0.7f); CHECK(src(0) == kFromFinger, "finger on the left half: chosen"); e->setParameter(e, kDuAsk0, 1); run(0.1); e->setParameter(e, kDuAsk0 + 1, 1); run(0.1); CHECK(P(kDuAsk0) == 0 && msg() == kDuAsks + 1, "tap on the other player: that one is asked"); e->setParameter(e, kDuAsk0 + 1, 0); run(0.1); CHECK(msg() == kDuStart && src(1) == kFromBend, "second tap: everything stays as it was");
    // each control moves only its paddle
    float a = P(kDuPad0), b = P(kDuPad0 + 1); turn(8, 0.4f); run(0.1); CHECK(P(kDuPad0) < a - 0.2f && P(kDuPad0 + 1) == b, "finger down: left paddle down (%.2f to %.2f)", a, P(kDuPad0)); a = P(kDuPad0); for (int v = 0; v < 6000; v += 400) { bend(v + 500); run(0.013); } bend(0); run(0.2); CHECK(P(kDuPad0 + 1) > b + 0.15f && P(kDuPad0) == a, "strip: right paddle only, stays after lifting");
    CHECK(P(kLeft) == 0.5f && P(kBoPaddle) == 0.5f, "the paddles of the other games stand still");
    e->setParameter(e, kDuAsk0, 1); run(0.1); turn(0, 0.6f); e->setParameter(e, kDuAsk0 + 1, 1); run(0.1); for (int v = 20; v < 60; v += 4) { midi(0xB0, 1, v); run(0.01); } CHECK(src(0) == 0 && src(1) == kFromMod, "Q-Link 1 against the mod wheel");
    bool reach = true; for (int g = 0; g < 4; ++g) { e->setParameter(e, kGear, g / 3.0f); for (float v : { 0.0f, 1.0f }) { turn(0, v); midi(0xB0, 1, (int)(v * 127)); run(0.3); const float want = v; reach = reach && P(kDuPad0) == want && P(kDuPad0 + 1) == want; } } CHECK(reach, "both walls within reach at every gear"); e->setParameter(e, kGear, 0);
    // a whole game: player 1 with the knob, player 2 with the mod wheel
    midi(0x90, 40, 100); run(0.2); CHECK(P(kDuRun) == 1 && msg() == kDuNone, "a pad starts"); peak = 0; blockMax = 0; c0 = calls; double sec = 0; bool synced = true, three = false, big = false; float lx = 0; int crossings = 0, side = 0;
    while (sec < 900 && msg() != kDuWins && msg() != kDuWins + 1) {
        for (int p = 0; p < 2; ++p) { float best = 9, y = 0.5f; for (int k = 0; k < duel::kBalls; ++k) { const float x = P(kDuBall0 + 2 * k); if (x > 0.93f) continue; const float d = p == 0 ? x : 1 - x; if (d < best) { best = d; y = P(kDuBall0 + 2 * k + 1); } }
            const float h = P(kDuSize0 + p) > 0.5f ? duel::kBigH : duel::kPadH, up = std::fmax(0.0f, std::fmin(1.0f, (13 + y * 494 - 15 - h / 2) / (490 - h) + (p ? 0.17f : 0.13f) * std::sin((float)sec * (2 + 0.3f * p)))); if (p == 0) e->setParameter(e, kDuKnob0, up); else midi(0xB0, 1, (int)((0.5f + (up - 0.5f) / 1.3f) * 127)); }
        run(0.025); sec += 0.025; const float x = P(kDuBall0); if (x < 0.93f) { const int now = x < 0.35f ? -1 : (x > 0.62f ? 1 : side); if (now != side) ++crossings; side = now; } lx = x;
        int on = 0; for (int k = 0; k < duel::kBalls; ++k) on += P(kDuBall0 + 2 * k) < 0.99f; if (on == 3 && !three) { three = true; dump("wthree"); } if ((P(kDuSize0) > 0.5f || P(kDuSize0 + 1) > 0.5f) && !big) { big = true; run(0.05); dump("wbig"); } if (sec > 9 && sec < 9.02) dump("wplay");
        for (int i = kDuRun; i < kNumParams; ++i) if (shown[i] != 0 && shown[i] != P(i)) synced = false; }
    (void)lx; const int s1 = plain(kDuScore0, 199), s2 = plain(kDuScore0 + 1, 199); std::printf("INFO %.0f s, %d : %d, sides changed %d times, %.0f messages a second, at most %ld in one block, peak %.2f\n", sec, s1, s2, crossings, (calls - c0) / sec, blockMax, peak);
    CHECK(std::max(s1, s2) >= 50 && P(kDuRun) == 0 && msg() == (s2 > s1 ? kDuWins + 1 : kDuWins), "first to 50 wins"); CHECK(synced, "host knows every shown value"); CHECK(three || big, "extras seen"); CHECK(peak > 0.05 && peak <= 0.5, "sounds, no clipping"); CHECK((calls - c0) / sec < 300 && blockMax <= 40, "not too many messages"); dump("wwon");
    run(1.2); midi(0x90, 40, 100); run(2); CHECK(P(kDuRun) == 1 && plain(kDuScore0, 199) + plain(kDuScore0 + 1, 199) < 12, "a pad starts the next game"); e->setParameter(e, kDuRun, 0); run(0.5); const float x = P(kDuBall0); energy = 0; run(1); CHECK(msg() == kDuPause && P(kDuBall0) == x && energy < 1e-3, "START button: pause, silent"); dump("wpause");
    e->setParameter(e, kDuExtras, 0); e->setParameter(e, kDuWin, 0); void* ch; VstIntPtr sz = e->dispatcher(e, effGetChunk, 0, 0, &ch, 0); std::vector<char> st((char*)ch, (char*)ch + sz);
    { AEffect* f = VSTPluginMain(host); f->dispatcher(f, effSetSampleRate, 0, 0, nullptr, 48000.0f); f->dispatcher(f, effMainsChanged, 0, 1, nullptr, 0); f->dispatcher(f, effSetChunk, 0, sz, st.data(), 0); for (int i = 0; i < 1000; ++i) f->processReplacing(f, nullptr, out, B); CHECK(std::lround(f->getParameter(f, kDuSource0 + 1) * (kNumSources - 1)) == kFromMod && f->getParameter(f, kDuRun) == 0 && f->getParameter(f, kDuExtras) == 0 && std::lround(f->getParameter(f, kGame) * 5) == 4, "project opened again: controls kept, stopped"); f->dispatcher(f, effClose, 0, 0, nullptr, 0); }
    e->setParameter(e, kBoRun, 1); run(0.2); CHECK(plain(kGame, 5) == 1 && P(kDuRun) == 0 && msg() == kDuTap, "Break Beat Box takes the pads"); e->dispatcher(e, effSetProgram, 0, 6, nullptr, 0); run(1); CHECK(plain(kGame, 5) == 4 && msg() == kDuStart && P(kBoRun) == 0, "program Break Beat Box Duo");
    e->dispatcher(e, effClose, 0, 0, nullptr, 0); std::printf("%d failures\n", fails); return fails;
}
