// The music of Coast Run. Needs MPC_PLUGIN_FOLDER = the project folder, so that Content/ is found.
#include "VintageGames.cpp"
static VstTimeInfo clockInfo{};
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { if (op == audioMasterVersion) return 2400; if (op == audioMasterGetTime) return (VstIntPtr)&clockInfo; return 0; }
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
int main()
{
    AEffect* e = VSTPluginMain(host); const int B = 64; std::vector<float> l(B), r(B); float* out[2] = { l.data(), r.data() }; clockInfo.tempo = 120;
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 48000.0f); e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    double sum = 0, peak = 0, jump = 0; float last = 0;
    auto run = [&](double sec) { sum = peak = jump = 0; long n = 0; for (long k = 0; k < (long)(sec * 48000 / B); ++k) { e->processReplacing(e, nullptr, out, B); for (int i = 0; i < B; ++i, ++n) { sum += l[i] * l[i]; peak = std::fmax(peak, std::fabs(l[i])); jump = std::fmax(jump, std::fabs(l[i] - last)); last = l[i]; } } sum = std::sqrt(sum / (double)n); };
    auto set = [&](int i, float v) { e->setParameter(e, i, v); };
    run(1); set(kPage, 3 / 6.0f); run(0.5); CHECK(sum == 0, "silent before the drive");
    set(kVolume, 0); set(kMusic, 1.0f); run(4); set(kRaRun, 1); run(1); run(3); const double full = sum;
    CHECK(full > 0.05 && peak < 1.0, "the drive has music: level %.3f, peak %.2f", full, peak);
    set(kMusic, 0.5f); run(1); run(3); CHECK(sum < full * 0.2 && sum > full * 0.02, "quieter: %.4f", sum);
    set(kMusic, 0.0f); run(1); run(2); CHECK(sum < full * 0.02, "lowest = off: %.4f", sum); char t[64] = {}; e->dispatcher(e, effGetParamDisplay, kMusic, 0, t, 0); CHECK(std::string(t) == "OFF", "shown as %s", t);
    set(kMusic, 1.0f); run(1); clockInfo.flags = kVstTransportPlaying; run(1); run(2); CHECK(sum < full * 0.02, "the MPC plays its own music: silent (%.4f)", sum); clockInfo.flags = 0; run(1); run(2); CHECK(sum > full * 0.4, "MPC stopped: music again");
    set(kRaRun, 0); run(1); run(1); CHECK(sum < 1e-4, "pause: silent");
    // the whole recording twice: no gap and no click where it repeats
    double inside = 0, least = 1; for (int i = 0; i < 100; ++i) { set(kMusic, i % 2 ? 1.0f : 0.999f); run(0.5); if (i > 2) { inside = std::fmax(inside, jump); least = std::fmin(least, sum); } }
    CHECK(least > full * 0.15, "50 s without a gap (quietest half second %.3f)", least); std::printf("INFO biggest step from sample to sample %.3f\n", inside); CHECK(inside < 0.5, "no click at the repeat");
    set(kMusic, 1.0f); set(kVolume, 1.0f); set(kRaRun, 1); run(20); CHECK(peak <= 1.0, "everything at the top: peak %.2f", peak);
    set(kRaRun, 0); set(kPage, 0); run(4); set(kMusic, 0.8f); run(1); CHECK(sum > 0.01, "start page: turning Music lets it be heard"); run(3); run(1); CHECK(sum < 1e-4, "and it stops again");
    e->dispatcher(e, effClose, 0, 0, nullptr, 0); std::printf("%d failures\n", fails); return fails;
}
