// The sound of the pinball table: hits open the tune, V I B E scratches the record. The hits are given to the plugin directly, no ball flies.
// An argument is a folder: writes a listening sample there.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "mpc_plugin.h"
#define private public
#include "VintageGames.cpp"
#undef private
static VstTimeInfo clockInfo{};
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : op == audioMasterGetTime ? (VstIntPtr)&clockInfo : 0; }
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
int main(int argc, char** argv)
{
    using namespace pinball;
    AEffect* e = VSTPluginMain(host); auto& v = *(VintageGames*)(mpc::Plugin*)e->object; const int B = 64; const float sr = 44100;
    std::vector<float> l(B), r(B), pcm; float* out[2] = { l.data(), r.data() }; clockInfo.tempo = 120;
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, sr); e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    auto note = [&](int n, bool on) { VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.midiData[0] = (char)(on ? 0x90 : 0x80); m.midiData[1] = (char)n; m.midiData[2] = 100; VstEvents ev{}; ev.numEvents = 1; ev.events[0] = (VstEvent*)&m; e->dispatcher(e, effProcessEvents, 0, 0, &ev, 0); };
    double energy = 0, peak = 0; int back = 0, forth = 0, last = 0; bool keep = false; double owed = 0; long blocks = 0;
    auto run = [&](double sec) { owed += sec * sr / B; for (; owed >= 1; owed -= 1) { if (++blocks > 200000) { std::printf("FAIL waits for ever\n"); std::exit(1); } e->processReplacing(e, nullptr, out, B); for (int i = 0; i < B; ++i) { energy += l[i] * l[i]; peak = std::fmax(peak, std::fabs(l[i])); if (keep) { pcm.push_back(l[i]); pcm.push_back(r[i]); } }
        const int d = (int)std::lround(e->getParameter(e, kPiDisc) * (kDiscSteps - 1)), step = (d - last + kDiscSteps + kDiscSteps / 2) % kDiscSteps - kDiscSteps / 2; forth += step > 0; back += step < 0; last = d; } };
    auto lead = [&] { return v.track_.level[beat::kLayers - 1]; };
    e->setParameter(e, kHelpSeen, 1); run(1); e->setParameter(e, kPage, 1); run(0.5); for (int n : { 60, 37, 38, 40 }) { note(n, true); note(n, false); run(0.05); }
    CHECK(e->getParameter(e, kPiRun) == 1, "the game runs, the ball waits"); if (fails) return 1;
    run(3); energy = 0; back = forth = 0; float most = 0; for (int i = 0; i < 300; ++i) { run(0.01); most = std::fmax(most, lead()); } CHECK(energy > 1 && most == 0, "kick and hat from the start, no tune"); CHECK(forth > 5 && back == 0, "the record turns one way (%d, %d)", forth, back);
    // a small hit: two beats of the tune; a ramp: two bars
    auto heard = [&](int event) { v.pinballEvents(event); int n = 0; for (int i = 0; i < 800; ++i) { run(0.01); n += v.tuneOpen_ > 0; } return n / 100.0; };
    const double beatLen = 60 / v.beatTempo_; double t = heard(kTarget); CHECK(std::fabs(t - 2 * beatLen) < 0.05, "a target opens the tune for two beats (%.2f s)", t); t = heard(kRampDone); CHECK(std::fabs(t - 8 * beatLen) < 0.05, "a ramp for two bars (%.2f s)", t);
    most = 0; v.pinballEvents(kRampDone); for (int i = 0; i < 400; ++i) { run(0.01); most = std::fmax(most, lead()); } CHECK(most > 0.8f, "and then the tune is heard"); run(3);
    // bumpers wait for the sixteenth
    { int at = v.beatStep_; while (v.beatStep_ == at) run(0.0015); run(0.02); at = v.beatStep_; v.pinballEvents(kTom); bool early = false; while (v.beatStep_ == at) { early |= v.hits_.skin > 0; run(0.0015); } CHECK(!early && v.hits_.skin > 0, "a bumper sounds on the next sixteenth"); }
    // a new layer begins with a bar
    { while (v.beatStep_ != 5) run(0.0015); v.pi_.layers = 3; run(0.05); const bool waits = v.playing_ == 2; while (v.beatStep_ != 0) run(0.0015); run(0.01); CHECK(waits && v.playing_ == 3, "a new layer begins with the bar"); }
    // V I B E
    for (bool& x : v.pi_.vibe) x = true; v.pi_.party = kPartyTime; run(0.1); v.pinballEvents(kVibeDone); for (int i = 0; i < 100 && v.scratchAt_ < 0; ++i) run(0.01);
    CHECK(v.scratchAt_ >= 0 && v.beatStep_ % 4 == 0, "V I B E: the scratch begins on a beat"); run(0.4); back = forth = 0; energy = 0; peak = 0; float drums = 0; int len = 0; while (v.scratchAt_ >= 0) { run(0.01); ++len; for (int i = 0; i < 5; ++i) drums = std::fmax(drums, v.track_.level[i]); }
    CHECK(drums < 0.5f, "the beat drops out (%.2f)", drums); CHECK(energy / len > 0.5 && peak < 0.99, "the scratch is heard (energy %.1f a hundredth, peak %.2f)", energy / len, peak); CHECK(back > 8 && forth > 8, "the record jerks to and fro (%d forth, %d back)", forth, back); CHECK(std::fabs(len / 100.0 + 0.4 - 4 * beatLen) < 0.08, "for one bar");
    most = 0; for (int i = 0; i < 300; ++i) { run(0.01); most = std::fmax(most, lead()); } CHECK(most > 0.8f, "then the beat is back, with the tune"); run(18); CHECK(v.pi_.party == 0 && !v.pi_.vibe[0], "after 20 seconds the letters go out");
    // --- something to listen to
    if (argc > 1)
        for (int style = 0; style < 2; ++style)
        {
            e->setParameter(e, kPiStyle, (float)style); v.pi_.layers = 2; v.playing_ = 2; v.quietTrack(); pcm.clear(); keep = true; uint32_t seed = 5; auto random = [&] { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8) / 16777216.0f; };
            const int drumsOf[5] = { kKick, kClap, kHat, kTom, kConga }; double now = 0; bool vibed = false; run(1.5);
            while (now < 34)
            {
                const double wait = 0.2 + 0.9 * random(); run(wait); now += wait; const float x = random();
                v.pi_.layers = std::min(5, 2 + (int)(now / 5)); if (now > 18 && !vibed) { vibed = true; v.pi_.party = 14; v.pinballEvents(kVibeDone); run(4); now += 4; }
                v.pinballEvents(x < 0.65f ? drumsOf[(int)(random() * 5)] : x < 0.75f ? kSlingHit : x < 0.88f ? kTarget : kOnRamp); if (x >= 0.88f) { run(0.5); v.pinballEvents(kRampDone); }
            }
            keep = false; std::vector<int16_t> s; const float loud = 1.6f; for (size_t i = 0; i < pcm.size(); ++i) s.push_back((int16_t)std::lround(std::tanh(pcm[i] * loud) * 30000 * std::fmin(1.0f, (pcm.size() - i) / 88200.0f)));
            const uint32_t bytes = (uint32_t)s.size() * 2, rate = 44100, per = rate * 4, all = bytes + 36, sixteen = 16; const uint16_t one = 1, two = 2, four = 4, bits = 16;
            FILE* f = std::fopen((std::string(argv[1]) + (style ? "/Flipper 3.0 Klang Electro.wav" : "/Flipper 3.0 Klang Boom Bap.wav")).c_str(), "wb"); if (!f) return 1;
            std::fwrite("RIFF", 1, 4, f); std::fwrite(&all, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f); std::fwrite(&sixteen, 4, 1, f); std::fwrite(&one, 2, 1, f); std::fwrite(&two, 2, 1, f); std::fwrite(&rate, 4, 1, f); std::fwrite(&per, 4, 1, f); std::fwrite(&four, 2, 1, f); std::fwrite(&bits, 2, 1, f); std::fwrite("data", 1, 4, f); std::fwrite(&bytes, 4, 1, f); std::fwrite(s.data(), 2, s.size(), f); std::fclose(f);
        }
    e->dispatcher(e, effClose, 0, 0, nullptr, 0); std::printf("%d failures\n", fails); return fails ? 1 : 0;
}
