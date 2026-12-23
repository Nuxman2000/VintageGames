// Coast Run through the VST interface. An argument is the start of file names for preview values.
#include "VintageGames.cpp"
#include <cstring>
static long calls = 0; static int wrongDigits = 0; static float shown[kNumParams];
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32 i, VstIntPtr, void*, float v) { if (op == audioMasterVersion) return 2400; if (op == audioMasterAutomate) { ++calls; shown[i] = v; } return 0; }
static_assert(kRaBest == 182 && kNumRoads == 6 && kStripFrames == 23 && kRaCar0 == 204 && kRaStrip == 213 && kRaGate == 218, "change art/racer_skin.py too");
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
int main(int argc, char** argv) {
    AEffect* e = VSTPluginMain(host); const int B = 64; std::vector<float> l(B), r(B); float* out[2] = { l.data(), r.data() };
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f); e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    double peak = 0, energy = 0; long blockMax = 0;
    auto run = [&](double sec) { for (long k = 0; k < (long)(sec * 44100 / B); ++k) { long c = calls; e->processReplacing(e, nullptr, out, B); blockMax = std::max(blockMax, calls - c); for (int i = 0; i < B; ++i) { peak = std::fmax(peak, std::fabs(l[i])); energy += l[i] * l[i]; } } };
    auto P = [&](int i) { return e->getParameter(e, i); }; auto plain = [&](int i, int max) { return (int)std::lround(P(i) * max); };
    auto midi = [&](int a, int b, int c) { VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.midiData[0] = (char)a; m.midiData[1] = (char)b; m.midiData[2] = (char)c; VstEvents ev{}; ev.numEvents = 1; ev.events[0] = (VstEvent*)&m; e->dispatcher(e, effProcessEvents, 0, 0, &ev, 0); };
    auto bend = [&](float v) { int b = v == 0 ? 8191 : (int)std::lround(8192 + v * 8191); midi(0xE0, b & 127, b >> 7); };
    auto kmh = [&] { return plain(kRaSpeed, 300); }; auto msg = [&] { return plain(kRaMessage, kNumRaMessages - 1); };
    auto dump = [&](const char* n) { if (argc < 2) return; FILE* f = std::fopen((std::string(argv[1]) + n + ".txt").c_str(), "w"); if (!f) return; for (int i = 0; i < kNumParams; ++i) std::fprintf(f, "%.6f\n", P(i)); std::fclose(f); };
    auto picture = [&] { const int i = plain(kRaStrip, 17) % 6; return i * kStripFrames + plain(kRaRoad0 + i, kStripFrames) - 1; }; auto oneRoad = [&] { return P(kRaRoad0 + plain(kRaStrip, 17) % 6) > 0 && picture() < 136 && plain(kRaStrip, 17) / 6 == plain(kRaScene, 2); };
    run(1); CHECK(msg() == kRaTap && oneRoad(), "fresh: TAP START, one road picture"); long c0 = calls; run(2); CHECK(calls == c0, "waiting: nothing sent (%ld)", calls - c0);
    e->setParameter(e, kRaSteer, 0.52f); run(0.1); CHECK(msg() == kRaStart && plain(kGame, 5) == 2, "turning the steering knob: the pads belong to Coast Run"); e->setParameter(e, kRaSteer, 0.5f); run(0.1); dump("rstart"); CHECK(plain(kRaGate, 48) > 10 && plain(kRaGate, 48) <= 24, "start banner (%d)", plain(kRaGate, 48));
    midi(0x90, 40, 100); run(2); const int k1 = kmh(); CHECK(P(kRaRun) == 1 && k1 > 80, "a pad starts and is the gas: %d km/h after 2 s", k1); midi(0x80, 40, 0); run(1); const int k2 = kmh(); CHECK(k2 < k1, "pad up: rolls out, %d km/h", k2);
    midi(0x90, 38, 100); run(0.5); CHECK(kmh() < k2 - 50, "a lower pad brakes: %d km/h", kmh()); midi(0x90, 38, 0); run(3); CHECK(kmh() < 20, "stands without gas");
    const int l0 = plain(kLeft, 100); bend(1); run(3); const int full = kmh(); bend(0); run(4); bend(0.4f); run(5); const int half = kmh(); CHECK(full > 150 && half > 90 && half < 180, "pitch bend is the gas: full %d, half way %d km/h", full, half); bend(0); run(0.5); const int k3 = kmh(); run(1); CHECK(kmh() < k3, "pitch bend back in the middle: foot off"); bend(-1); run(1.5); CHECK(kmh() < 15, "pitch bend down brakes"); bend(0); CHECK(plain(kLeft, 100) == l0, "Scope Tennis's paddle is not moved");
    e->setParameter(e, kRaRun, 0); run(0.5); CHECK(msg() == kRaPause, "START button: pause"); energy = 0; run(1); CHECK(energy < 1e-3, "pause is silent"); const int t0 = plain(kRaTime, 99); run(2); CHECK(plain(kRaTime, 99) == t0, "the clock stands"); midi(0x90, 45, 1); midi(0x80, 45, 0); run(0.2); CHECK(P(kRaRun) == 1, "a pad goes on");
    // steering
    e->setParameter(e, kGear, 0); bend(0.5f); run(1); e->setParameter(e, kRaSteer, 0.85f); run(0.7); const float right = P(kRaX); CHECK(right > 0.6f && P(kRaLook) >= 0.5f, "knob to the right: car right (%.2f)", right); char text[64] = {}; e->dispatcher(e, effGetParamDisplay, kRaSteer, 0, text, 0); CHECK(!std::strcmp(text, "RIGHT 70"), "shown as %s", text); e->setParameter(e, kRaSteer, 0.15f); run(0.9); CHECK(P(kRaX) < 0.4f, "knob to the left: car left (%.2f)", P(kRaX));
    e->setParameter(e, kGear, 1); e->setParameter(e, kRaSteer, 1.0f); run(1.5); CHECK(P(kRaX) * 1000 + 83 < 1000, "outermost place stays inside the field (%.3f)", P(kRaX)); dump("rsand"); e->setParameter(e, kRaSteer, 0.5f); e->setParameter(e, kGear, 0);
    // time over, then a robot drives with the knob; the screen must match all the time
    bend(0); while (P(kRaRun) == 1) run(0.5); run(0.3); CHECK(msg() == kRaOver && plain(kRaTime, 99) == 0, "TIME OVER"); dump("rover"); run(1); midi(0x90, 40, 100); run(0.1); CHECK(P(kRaRun) == 1 && plain(kRaStage, 98) == 0, "a pad starts the next drive");
    calls = 0; blockMax = 0; peak = 0; double sec = 0; bool road = true, synced = true, check = false, close = false, curve = false; int top = 0, cars = 0, pictures = 0, last = -1;
    double gateSeen = 0; int gateMax = 0, lastGate = 0, lastScene = plain(kRaScene, 2), sceneCount = 0; bool gateDump = false, lateScene = false; int looks = 0; float steer = 0.5f; while (P(kRaRun) == 1 && sec < 150) {
        float goal = 0.5f; const int bi = picture(); const float bendNow = (bi / 8) / 8.0f - 1; const float v = P(kRaSpeed);
        for (int i = 0; i < 3; ++i) { const int look = plain(kRaCar0 + 3 * i + 2, 27); if (look > 9 && std::fabs(P(kRaCar0 + 3 * i) - P(kRaX)) < 0.16f) goal = P(kRaCar0 + 3 * i) > 0.5f ? 0.32f : 0.7f; if (look > 0) ++cars; if (look > 18) { if (!close) dump("rnear"); close = true; } }
        const float want = mpc::clamp(goal + bendNow * v * v * 0.8f, 0.0f, 1.0f); steer += mpc::clamp(want - steer, -0.08f, 0.08f); e->setParameter(e, kRaSteer, steer);
        midi(0xE0, 127, std::fabs(bendNow) > 0.6f && v > 0.85f ? 100 : 127); run(0.025); sec += 0.025; top = std::max(top, kmh()); if (msg() == kRaCheck && !check) { check = true; dump("rcheck"); }
        if (std::fabs(bendNow) > 0.6f && !curve && sec > 12) { curve = true; dump("rcurve"); }
        const int gate = plain(kRaGate, 48), scene = plain(kRaScene, 2); if (gate > 24) { gateSeen += 0.025; if (gate >= 40 && !gateDump) { gateDump = true; dump("rgate"); } } gateMax = std::max(gateMax, gate); if (scene != lastScene) { ++sceneCount; if (lastGate < 44) lateScene = true; lastScene = scene; } lastGate = gate;
        looks |= 1 << plain(kRaLook, 2); if (bi != last) { ++pictures; last = bi; } if (!oneRoad()) road = false; { auto num = [&](int at, int n) { int v = 0; for (int i = 0; i < n; ++i) v = v * 10 + std::max(0, plain(at + i, 10) - 1); return v; }; if (num(kRaDigit0, 2) != plain(kRaTime, 99) || num(kRaDigit0 + 2, 6) != plain(kRaScore, 999999) || num(kRaDigit0 + 8, 6) != plain(kRaBest, 999999) || num(kRaDigit0 + 14, 2) != 1 + plain(kRaStage, 98) || num(kRaDigit0 + 16, 3) != plain(kRaSpeed, 300)) ++wrongDigits; } for (int i = kRaScore; i < kNumParams; ++i) if (shown[i] != 0 && shown[i] != P(i)) synced = false;
    }
    CHECK(wrongDigits == 0, "the digits of the machine show the numbers (%d wrong)", wrongDigits);
    std::printf("INFO %.0f s, stage %d, %d points, top %d km/h; %.0f road pictures and %.0f messages a second, at most %ld in one block; peak %.2f\n", sec, 1 + plain(kRaStage, 98), plain(kRaScore, 999999), top, pictures / sec, calls / sec, blockMax, peak);
    CHECK(gateSeen > 0.6 && gateMax > 44 && gateMax <= 48, "checkpoint banner seen for %.1f s, up to size %d", gateSeen, gateMax - 24); CHECK(sceneCount >= 1 && !lateScene, "new landscape under the banner (%d)", sceneCount);
    CHECK(road, "always exactly one road picture"); CHECK(synced, "host knows every shown value"); CHECK(check && close && curve && cars > 0, "checkpoint, bends and traffic seen"); CHECK(top > 270, "reaches top speed"); CHECK(peak > 0.03 && peak < 0.99, "engine heard, no clipping");
    CHECK(looks == 7, "all three pictures of the own car are used"); run(0.5); const int best = plain(kRaBest, 999999); CHECK(best > 0, "best drive %d", best); run(1); midi(0x90, 40, 100); run(1); CHECK(P(kRaRun) == 1, "driving again");
    void* ch; VstIntPtr sz = e->dispatcher(e, effGetChunk, 0, 0, &ch, 0); std::vector<char> st((char*)ch, (char*)ch + sz); e->dispatcher(e, effSetChunk, 0, sz, st.data(), 0); run(1); CHECK(P(kRaRun) == 0 && msg() == kRaStart && plain(kRaBest, 999999) == best, "project saved during a drive: opens stopped, best drive kept");
    e->setParameter(e, kBoRun, 1); run(0.2); CHECK(plain(kGame, 5) == 1 && msg() == kRaTap, "Break Beat Box takes the pads"); e->dispatcher(e, effSetProgram, 0, 5, nullptr, 0); run(1); CHECK(plain(kGame, 5) == 2 && msg() == kRaStart && P(kBoRun) == 0, "program Coast Run");
    // even movement of the stripes, for both choices of Road
    for (int half = 0; half < 2; ++half) { e->setParameter(e, kRaDetail, (float)half); e->setParameter(e, kRaTraffic, 0); e->setParameter(e, kRaSteer, 0.5f); run(1.5); midi(0x90, 40, 100); run(7); std::printf("INFO after 7 s: %d km/h\n", kmh()); while (kmh() < 200) run(0.1); int last2 = picture() % 8, odd = 0, moves = 0; long since = 0, gap = 0;
        for (int k = 0; k < 2756; ++k) { long c = calls; e->processReplacing(e, nullptr, out, B); (void)c; ++since; const int now = picture() % 8; if (now != last2) { const int d = (now - last2 + 8) % 8; if (d != 1 + half) { ++odd; std::printf("INFO step %d at %d\n", d, k); } if (moves > 1 && std::labs(since - gap) > 1) { ++odd; std::printf("INFO gap %ld after %ld at %d\n", since, gap, k); } ++moves; gap = since; since = 0; last2 = now; } }
        CHECK(odd == 0 && moves > (half ? 70 : 150), "Road %s at %d km/h: %d moves in 4 s, all alike (%d odd)", half ? "Half" : "Full", kmh(), moves, odd); midi(0x80, 40, 0); e->setParameter(e, kRaRun, 0); run(0.3); }
    e->setParameter(e, kRaDetail, 0); e->setParameter(e, kRaTraffic, 0.667f);
    // the gears a player gets: a driver who only looks at the car and corrects with the knob
    for (int gear = 0; gear < 4; ++gear) {
        const float shownGear = gear == 0 ? P(kGear) : (gear - 1) / 3.0f; if (gear) e->setParameter(e, kGear, shownGear);
        e->setParameter(e, kRaSteer, 0.5f); run(1.5); midi(0x90, 40, 100); midi(0x80, 40, 0); run(0.05); double secs = 0, sand = 0; int fastest = 0; float knob = 0.5f;
        while (P(kRaRun) == 1 && secs < 60) { const int bi = picture(); const float b = (bi / 8) / 8.0f - 1;
            knob = mpc::clamp(knob + mpc::clamp((0.5f - P(kRaX)) * 0.5f, -0.05f, 0.05f), 0.0f, 1.0f); e->setParameter(e, kRaSteer, knob); midi(0xE0, 127, std::fabs(b) > 0.5f ? 100 : 127); run(0.05); secs += 0.05; fastest = std::max(fastest, kmh()); if (std::fabs(P(kRaX) - 0.5f) > 0.35f) sand += 0.05; }
        CHECK(fastest > 200 && sand < 0.1 * secs, "gear %s: up to %d km/h, %.1f of %.0f s in the sand", gear ? std::to_string(gear - 1).c_str() : "of the program", fastest, sand, secs); e->setParameter(e, kRaRun, 0); bend(0); while (msg() != kRaOver && msg() != kRaPause) run(0.1);
    }
    e->dispatcher(e, effClose, 0, 0, nullptr, 0); std::printf("%d failures\n", fails); return fails;
}
