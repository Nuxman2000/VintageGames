// Plays the plugin through its VST interface with a fake host.
#include "VintageGames.cpp"
#include <cstdio>
#include <vector>
static long calls = 0; static float shown[kNumParams];
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32 i, VstIntPtr, void*, float v) {
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterAutomate) { ++calls; shown[i] = v; }
    return 0;
}
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
int main() {
    AEffect* e = VSTPluginMain(host);
    const int B = 64; std::vector<float> l(B), r(B); float* out[2] = { l.data(), r.data() };
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f); e->dispatcher(e, effSetBlockSize, 0, B, nullptr, 0);
    e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    double peak = 0; long mostPerBlock = 0;
    auto run = [&](double sec) { for (long k = 0; k < (long)(sec * 44100 / B); ++k) { long c = calls; e->processReplacing(e, nullptr, out, B);
        if (calls - c > mostPerBlock) mostPerBlock = calls - c; for (int i = 0; i < B; ++i) { peak = std::fmax(peak, std::fabs(l[i])); peak = std::fmax(peak, std::fabs(r[i])); } } };
    auto P = [&](int i) { return e->getParameter(e, i); };
    auto note = [&] { VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.midiData[0] = (char)0x90; m.midiData[1] = 36; m.midiData[2] = 100;
        VstEvents ev{}; ev.numEvents = 1; ev.events[0] = (VstEvent*)&m; e->dispatcher(e, effProcessEvents, 0, 0, &ev, 0); };
    run(1.0); CHECK(P(kMessage) == 0.2f && P(kRun) == 0 && peak == 0, "idle: START message, silent");
    long c0 = calls; run(5.0); CHECK(calls == c0, "idle: nothing sent to the host (%ld)", calls - c0);

    // knob reach for every gear, 2 players, stopped game: both ends reachable after any movement
    e->setParameter(e, kPlayers, 0.5f); bool reach = true, dir = true;
    for (int g = 0; g < 4; ++g) { e->setParameter(e, kGear, g / 3.0f); srand(5);
        for (int t = 0; t < 200; ++t) { for (int s = 0; s < 2; ++s) { int k = s ? kRight : kLeft, d = s ? kShowRight : kShowLeft;
            e->setParameter(e, k, rand() / (float)RAND_MAX); run(0.03); float a = P(d); e->setParameter(e, k, std::fmin(1.0f, P(k) + 0.05f)); run(0.03); if (P(d) > a) dir = false;
            e->setParameter(e, k, 1); run(0.03); if (P(d) != 0) reach = false; e->setParameter(e, k, 0); run(0.03); if (P(d) != 1) reach = false; } } }
    CHECK(reach, "knobs reach both ends in every gear"); CHECK(dir, "turning right moves up");

    // one player: both knobs move the left paddle, in turn and without a jump, and always show the same
    e->setParameter(e, kPlayers, 0); e->setParameter(e, kGear, 2 / 3.0f); run(0.1);
    { bool ok = true, same = true, both = true, still = true; srand(9); const float right = P(kShowRight);
      for (int t = 0; t < 300; ++t) { const int k = rand() % 2 ? kRight : kLeft; const float a = P(kShowLeft), v = std::fmin(1.0f, std::fmax(0.0f, P(k) + (rand() % 2 ? 0.03f : -0.03f))), was = P(k);
        e->setParameter(e, k, v); run(0.03); const float d = P(kShowLeft) - a; if (std::fabs(d) > 0.08f || (v > was && d > 0) || (v < was && d < 0)) ok = false; if (std::fabs(P(kLeft) - P(kRight)) > 0.001f) same = false; if (P(kShowRight) != right) still = false; }
      for (int k : { (int)kLeft, (int)kRight }) { e->setParameter(e, k, 1); run(0.03); if (P(kShowLeft) != 0) both = false; e->setParameter(e, k, 0); run(0.03); if (P(kShowLeft) != 1) both = false; }
      CHECK(ok && same, "1 player: both knobs move the left paddle smoothly and show the same"); CHECK(both, "1 player: each of them reaches both ends"); CHECK(still, "1 player: the right paddle stays with the computer"); }
    e->setParameter(e, kPlayers, 0.5f); e->setParameter(e, kLeft, 0.5f); e->setParameter(e, kRight, 0.5f); run(0.1);
    // wheels (still 2 players): positions, both mappings, handing over to the knob, computer paddle left alone
    auto midi = [&](int a, int b, int c) { VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.midiData[0] = (char)a; m.midiData[1] = (char)b; m.midiData[2] = (char)c;
        VstEvents ev{}; ev.numEvents = 1; ev.events[0] = (VstEvent*)&m; e->dispatcher(e, effProcessEvents, 0, 0, &ev, 0); };
    CHECK(std::fabs(P(kWheels) - 0.5f) < 0.01f, "default: both wheels move left");
    e->setParameter(e, kGear, 0);     // 1x: knob and paddle stand at the same place
    { // touchpad feel: strokes of pitch bend, 77 values a second; returns how far the paddle went (field lengths)
      auto bend = [&](float v) { int b = (int)(v * 16383); midi(0xE0, b & 127, b >> 7); };
      auto stroke = [&](float a, float b, float sec) { float p0 = P(kLeft); int n = (int)(sec * 77); for (int i = 0; i <= n; ++i) { bend(a + (b - a) * i / n); run(0.013); } midi(0xE0, 127, 63); run(0.2); return P(kLeft) - p0; };
      for (int f = 0; f < 2; ++f) { e->setParameter(e, kStripFeel, f * 0.5f); e->setParameter(e, kLeft, 0.1f); run(0.1);
        float slow = stroke(0.3f, 0.5f, 1.0f); e->setParameter(e, kLeft, 0.1f); run(0.1); float fast = stroke(0.2f, 0.8f, 0.2f);
        CHECK(slow > 0.08f && slow < 0.25f && fast > 0.75f, "%s: slow 20 %% stroke moves %.0f %%, fast 60 %% stroke moves %.0f %%", f ? "Medium" : "Fine", slow * 100, fast * 100); }
      e->setParameter(e, kStripFeel, 0); e->setParameter(e, kLeft, 0.5f); run(0.1); float a = P(kLeft); bend(0.95f); run(0.3); CHECK(std::fabs(P(kLeft) - a) < 0.001f, "touching the strip elsewhere: no jump");
      midi(0xE0, 127, 63); run(0.1); bend(0.1f); run(0.3); CHECK(std::fabs(P(kLeft) - a) < 0.001f, "lift and touch again: no jump");
      float up = stroke(0.2f, 0.9f, 0.3f) + stroke(0.2f, 0.9f, 0.3f); CHECK(P(kLeft) > 0.99f && up > 0, "two strokes reach the top"); stroke(0.9f, 0.1f, 0.3f); stroke(0.9f, 0.1f, 0.3f); CHECK(P(kLeft) < 0.01f, "two strokes reach the bottom"); }
    e->setParameter(e, kStripFeel, 1); e->setParameter(e, kWheels, 0);
    midi(0xB0, 1, 127); run(0.15); CHECK(P(kShowLeft) == 0 && P(kLeft) == 1, "mod wheel up: left paddle at the top, knob taken along");
    midi(0xB0, 1, 0); run(0.15); CHECK(P(kShowLeft) == 1 && P(kLeft) == 0, "mod wheel down: left paddle at the bottom");
    midi(0xE3, 127, 127); run(0.15); CHECK(P(kShowRight) == 0 && P(kShowLeft) == 1, "pitch bend up moves the right paddle only");
    midi(0xE3, 0, 64); run(0.15); CHECK(P(kShowRight) == 0, "strip released (0): paddle stays"); midi(0xE3, 127, 63); run(0.15); CHECK(P(kShowRight) == 0, "strip released (-1): paddle stays");
    CHECK(std::fabs(P(kMidiSeen) - 2 / 3.0f) < 0.01f, "lamp shows BEND"); run(2); CHECK(P(kMidiSeen) == 0, "lamp goes out"); midi(0xB0, 74, 5); run(0.1); CHECK(P(kMidiSeen) == 1, "lamp shows an unknown controller");
    { bool mono = true; std::vector<float> seen; float last = 2; for (int v = 0; v < 128; ++v) { midi(0xB0, 1, v); run(0.03); float a = P(kShowLeft); if (a > last) mono = false; if (a != last) seen.push_back(a); last = a; }
      CHECK(mono && seen.size() > 95, "mod wheel sweep: %d different positions, never backwards", (int)seen.size()); }
    e->setParameter(e, kGear, 0); midi(0xB0, 1, 64); run(0.15); { float a = P(kShowLeft); e->setParameter(e, kLeft, P(kLeft) + 0.05f); run(0.05); float b = P(kShowLeft);
      CHECK(b < a && a - b < 0.08f, "the knob goes on where the wheel stopped, no jump"); }
    e->setParameter(e, kWheels, 0.25f); midi(0xB0, 1, 127); run(0.15); CHECK(P(kShowRight) == 0, "Mod R Bend L: mod wheel moves right");
    e->setParameter(e, kWheels, 1.0f); midi(0xB0, 1, 0); run(0.15); CHECK(P(kShowRight) == 0, "Off: wheel ignored");
    e->setParameter(e, kWheels, 0.25f); e->setParameter(e, kPlayers, 0); { float a = P(kShowRight); midi(0xB0, 1, 0); run(0.15); CHECK(P(kShowRight) == a, "1 player: the computer's paddle is left alone"); }
    e->setParameter(e, kWheels, 0); midi(0xE0, 0, 0); run(0.15); CHECK(P(kShowLeft) == 1, "1 player: pitch bend moves YOUR paddle (bottom)"); midi(0xE0, 127, 127); run(0.15); CHECK(P(kShowLeft) == 0, "... and to the top");
    e->dispatcher(e, effSetProgram, 0, 3, nullptr, 0); run(0.5); note(); run(2.0);
    CHECK(P(kRun) == 1 && P(kMessage) == 0, "a pad starts the game");
    e->setParameter(e, kRun, 0); run(0.1); float x = P(kBallX); run(1); CHECK(P(kBallX) == x && P(kMessage) == 0.4f, "pause: ball stands, PAUSE shown");
    e->setParameter(e, kRun, 1); run(0.2); CHECK(P(kBallX) != x, "goes on after the pause");
    e->setParameter(e, kStripFeel, 0);
    bool one = true, synced = true; double sec = 0; c0 = calls; mostPerBlock = 0;
    while (P(kRun) == 1 && sec < 1800) { run(0.05); sec += 0.05; for (int c = 0; c < 40; ++c) if (calls > c0 && shown[kColumn0 + c] != 0) one = false;
        for (int i = kBallX; i < kColumn0; ++i) if (calls > c0 && shown[i] != 0 && shown[i] != P(i)) synced = false; }
    CHECK(sec < 1800, "demo game ends after %.0f s, score %.0f:%.0f", sec, P(kScoreLeft) * 11, P(kScoreRight) * 11);
    CHECK(one, "nothing is sent for the page BLOCK that is gone"); CHECK(synced, "host knows every shown value");
    std::printf("INFO messages to the host: %.0f a second, at most %ld in one block; sound peak %.2f\n", (calls - c0) / sec, mostPerBlock, peak);
    CHECK(peak > 0.05 && peak <= 0.9, "beeps heard, no clipping");
    run(1.5); CHECK(P(kMessage) >= 0.6f, "winner shown"); note(); run(0.2); CHECK(P(kRun) == 1 && P(kScoreLeft) == 0 && P(kScoreRight) == 0, "next game starts at 0:0");
    run(3); void* ch; VstIntPtr sz = e->dispatcher(e, effGetChunk, 0, 0, &ch, 0); std::vector<char> st((char*)ch, (char*)ch + sz);
    e->dispatcher(e, effSetChunk, 0, sz, st.data(), 0); run(1); CHECK(P(kRun) == 0 && P(kMessage) == 0.2f && P(kBallX) == 0.5f, "a project saved during a game opens stopped");
    e->dispatcher(e, effClose, 0, 0, nullptr, 0); std::printf("%d failures\n", fails); return fails;
}


