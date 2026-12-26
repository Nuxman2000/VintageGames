// The help cards: when they open and close, and that nothing plays meanwhile. An argument writes the states for pictures.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include "mpc_plugin.h"
#define private public
#include "VintageGames.cpp"
#undef private
static int fails = 0; static long calls = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static_assert(kHelp == 885 && kHelpAsk == 886 && kHelpSeen == 887 && kNumParams == 911, "art/help_skin.py");
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { if (op == audioMasterVersion) return 2400; if (op == audioMasterAutomate) ++calls; return 0; }
int main(int argc, char** argv)
{
    AEffect* e = VSTPluginMain(host); auto& v = *(VintageGames*)(mpc::Plugin*)e->object; const int B = 64; std::vector<float> l(B), r(B); float* out[2] = { l.data(), r.data() };
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f); e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    auto run = [&](double sec) { for (long k = 0; k < (long)(sec * 44100 / B) + 1; ++k) e->processReplacing(e, nullptr, out, B); };
    auto P = [&](int i) { return e->getParameter(e, i); }; auto set = [&](int i, float v) { e->setParameter(e, i, v); };
    auto page = [&] { return (int)std::lround(P(kPage) * 7); };
    auto note = [&](int n) { for (int on : { 1, 0 }) { VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.midiData[0] = (char)(on ? 0x90 : 0x80); m.midiData[1] = (char)n; m.midiData[2] = 100;
        VstEvents ev{}; ev.numEvents = 1; ev.events[0] = (VstEvent*)&m; e->dispatcher(e, effProcessEvents, 0, 0, &ev, 0); run(0.02); } };
    const int runs[8] = { -1, kRun, kLvRun, kRaRun, kLvRun, kLvRun, kLvRun, kLvRun };
    run(1); CHECK(P(kHelp) == 0 && page() == 0, "start page without a card");
    bool first = true, second = true, asked = true, still = true, closed = true, plays = true, quiet = true, gone = true;
    for (int p = 1; p <= 7; ++p)
    {
        set(kPage, p / 7.0f); run(0.1); if (P(kHelp) != 1 || page() != p) first = false;
        if (argc > 1) { FILE* f = std::fopen((std::string(argv[1]) + "help" + std::to_string(p) + ".txt").c_str(), "w"); if (f) { for (int i = 0; i < kNumParams; ++i) std::fprintf(f, "%.6f\n", P(i)); std::fclose(f); } }
        run(0.5); const long c = calls; run(1); if (calls - c > 60) quiet = false;
        note(60); if (P(kHelp) != 0) closed = false; run(0.2); if (P(runs[p]) != 0 || P(kLvLearn) != 0) still = false;
        note(60); run(0.2); if (p == 4 || p == 6 || p == 7 ? !v.live_.active() : P(runs[p]) != 1) plays = false;      // three of them ask for pads first
        set(kPage, 0); run(0.1); set(kPage, p / 7.0f); run(0.1); if (P(kHelp) != 0) second = false;
        set(kPage, 0); run(0.1); set(kHelpAsk, p / 7.0f); run(0.1); if (P(kHelp) != 1 || page() != p || P(kHelpAsk) != 0) asked = false;
        set(kPage, 0); run(0.1); if (P(kHelp) != 0) gone = false;
        // the MPC may give a tap on "?" to the tile below it as well, before or after
        set(kPage, p / 7.0f); run(0.01); set(kHelpAsk, p / 7.0f); run(0.1); if (P(kHelp) != 1 || page() != p) asked = false;
        set(kHelp, 0); run(0.1); if (P(kHelp) != 0 || page() != p) closed = false; set(kPage, 0); run(0.1);
    }
    CHECK(first, "the first time a tile opens the game with its card"); CHECK(second, "the second time without"); CHECK(asked, "? always opens it"); CHECK(closed, "a pad or a tap closes it");
    CHECK(still, "this pad does not start the game"); CHECK(plays, "the next one does"); CHECK(quiet, "few messages while the card is open"); CHECK(gone, "MENU closes it");
    set(kHelpAsk, 1 / 7.0f); run(0.1); set(kRun, 1); run(0.1); CHECK(P(kHelp) == 0 && P(kRun) == 1, "START closes it and starts");
    set(kPage, 0); run(0.1); note(60); run(0.1); CHECK(page() == 1 && P(kRun) == 1 && P(kHelp) == 0, "a pad on the start page goes on playing");
    set(kPage, 0); run(0.1); set(kHelpAsk, 3 / 7.0f); run(0.1); void* ch; VstIntPtr sz = e->dispatcher(e, effGetChunk, 0, 0, &ch, 0); std::vector<char> st((char*)ch, (char*)ch + sz);
    AEffect* f = VSTPluginMain(host); f->dispatcher(f, effSetSampleRate, 0, 0, nullptr, 48000.0f); f->dispatcher(f, effMainsChanged, 0, 1, nullptr, 0); f->dispatcher(f, effSetChunk, 0, sz, st.data(), 0); for (int i = 0; i < 1000; ++i) f->processReplacing(f, nullptr, out, B);
    CHECK(f->getParameter(f, kHelp) == 0 && f->getParameter(f, kHelpSeen) == 1, "a project remembers which cards were seen and opens without one");
    f->dispatcher(f, effClose, 0, 0, nullptr, 0); e->dispatcher(e, effClose, 0, 0, nullptr, 0); std::printf("%d failures\n", fails); return fails;
}
