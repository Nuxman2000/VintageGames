// The paddle of Break Beat Box: knob, strip and mod wheel, above all when the extra FAST begins and ends.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#define private public
#define protected public
#include "VintageGames.cpp"
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
int main() {
    AEffect* e = VSTPluginMain(host); VintageGames& g = *static_cast<VintageGames*>(e->object);
    const int B = 64; std::vector<float> l(B), r(B); float* out[2] = { l.data(), r.data() };
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f); e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    auto run = [&](double sec) { for (long k = 0; k < (long)(sec * 44100 / B) + 1; ++k) e->processReplacing(e, nullptr, out, B); };
    auto midi = [&](int a, int b, int c) { VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.midiData[0] = (char)a; m.midiData[1] = (char)b; m.midiData[2] = (char)c; VstEvents ev{}; ev.numEvents = 1; ev.events[0] = (VstEvent*)&m; e->dispatcher(e, effProcessEvents, 0, 0, &ev, 0); };
    auto up = [&] { return 1.0f - g.bo_.pad; };
    auto fast = [&](bool on) { g.bo_.left[breakout::kFast] = on ? 1000.0f : 0.0f; };
    run(0.5); e->setParameter(e, kBoPaddle, 0.52f); run(0.05); g.bo_.state = breakout::State::Ready;

    // The MPC keeps its own value of the knob: it goes on counting from there, whatever the plugin wrote
    float worst = 0; srand(3);
    for (int t = 0; t < 400; ++t) {
        fast(false); float k = e->getParameter(e, kBoPaddle);
        for (int i = 0; i < 40; ++i) {
            if (i == 13) fast(true);
            if (i == 27) fast(false);
            const float d = (rand() % 5 - 2) * 0.01f; k = std::fmin(1.0f, std::fmax(0.0f, k + d));
            const float before = up(); e->setParameter(e, kBoPaddle, k); run(0.004);
            if (k > 0.0f && k < 1.0f) worst = std::fmax(worst, std::fabs(up() - before));
        }
    }
    CHECK(worst < 0.16f, "FAST begins and ends while the knob turns in steps of up to 2 %%: largest move %.0f %% of the field", worst * 100);
    bool reach = true; for (int f = 0; f < 2; ++f) for (int t = 0; t < 100; ++t) { fast(rand() & 1); e->setParameter(e, kBoPaddle, rand() / (float)RAND_MAX); run(0.005); fast(f); e->setParameter(e, kBoPaddle, 1); run(0.005); reach = reach && up() > 0.999f; e->setParameter(e, kBoPaddle, 0); run(0.005); reach = reach && up() < 0.001f; }
    CHECK(reach, "knob: both ends always within reach");

    fast(false); int lo = 0, hi = 127; bool mono = true; float last = -1;
    for (int v = 0; v < 128; ++v) { midi(0xB0, 1, v); run(0.12); const float u = up(); if (u < last - 1e-4f) mono = false; last = u; if (u < 0.001f) lo = v; if (u > 0.999f && hi == 127) hi = v; }
    CHECK(mono && lo >= 6 && hi <= 121, "mod wheel: bottom reached at %d, top at %d of 127", lo, hi);
    for (int f = 0; f < 2; ++f) { fast(f); midi(0xB0, 1, 64); run(0.2); const float u = up(); midi(0xB0, 1, 90); run(0.02); std::printf("INFO mod wheel after 20 ms: %.0f %% of the way", (up() - u) / 0.245f * 100); run(0.2); std::printf(", in the end at %.2f\n", up()); }

    auto stroke = [&](float a, float b, float sec) { const float p = up(); const int n = (int)(sec * 77); for (int i = 0; i <= n; ++i) { const int v = (int)((a + (b - a) * i / n) * 16383); midi(0xE0, v & 127, v >> 7); run(0.013); } midi(0xE0, 127, 63); run(0.1); return up() - p; };
    for (int f = 0; f < 2; ++f) { fast(false); e->setParameter(e, kStripFeel, f * 0.5f); midi(0xB0, 1, 10); run(0.2); const float slow = stroke(0.3f, 0.5f, 1.0f); midi(0xB0, 1, 0); run(0.2); const float mid = stroke(0.3f, 0.6f, 0.4f); midi(0xB0, 1, 0); run(0.2); const float quick = stroke(0.2f, 0.8f, 0.2f);
        std::printf("INFO strip %s: slow 20 %% -> %.0f %%, normal 30 %% -> %.0f %%, quick 60 %% -> %.0f %%\n", f ? "Medium" : "Fine", slow * 100, mid * 100, quick * 100); }
    e->dispatcher(e, effClose, 0, 0, nullptr, 0); std::printf("%d failures\n", fails); return fails;
}
