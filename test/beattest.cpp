// The growing track of the pinball without the plugin. An argument is a folder: writes both styles as WAV, one more layer every two bars.
#include "beat.h"
#include <algorithm>
#include <cstdio>
#include <string>
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
int main(int argc, char** argv)
{
    const float sr = 44100; const int tick = 88;
    for (int n = 0; n < beat::kStyles; ++n)
    {
        const beat::Style& s = beat::kStyle[n]; beat::Track t; t.prepare(sr); std::vector<float> out; double energy[8] = {}; double peak = 0; int steps = 0, last = -1; bool bad = false;
        const double bar = 240.0 / s.bpm; const long total = (long)(16 * bar * sr);
        for (long i = 0; i < total; ++i)
        {
            const int part = (int)(i / sr / (2 * bar)), level = std::min(6, part + 1);
            if (i % tick == 0) { float loud[6]; for (int k = 0; k < 6; ++k) loud[k] = k < level ? 1.0f : 0.0f; t.step(s, s.bpm, tick / sr, loud, part >= 7); if (t.shown != last) { ++steps; last = t.shown; } }
            float l, r; t.next(l, r); if (!(std::fabs(l) < 4 && std::fabs(r) < 4)) bad = true; peak = std::max(peak, (double)std::max(std::fabs(l), std::fabs(r))); energy[part] += l * l + r * r; out.push_back(l); out.push_back(r);
        }
        CHECK(!bad && peak < 2.5 && peak > 0.5, "style %d: peak %.2f", n, peak); CHECK(steps >= 254 && steps <= 257, "sixteen bars have %d sixteenths", steps);
        std::printf("INFO energy per part:"); for (double e : energy) std::printf(" %.0f", e); std::printf("\n"); CHECK(energy[6] > 1.2 * energy[0], "the track gets fuller");
        { float quiet[6] = {}; double rest = 0; for (int i = 0; i < 3 * sr; ++i) { if (i % tick == 0) t.step(s, s.bpm, tick / sr, quiet, false); float l, r; t.next(l, r); if (i > 2.5 * sr) rest = std::max(rest, (double)std::fabs(l)); } CHECK(rest < 0.01, "no layer: silent (%.4f)", rest); }
        if (argc < 2) continue;
        std::vector<int16_t> pcm; for (float x : out) pcm.push_back((int16_t)std::lround(std::tanh(x * 0.8f) * 26000)); const uint32_t bytes = (uint32_t)pcm.size() * 2, rate = 44100, per = rate * 4, all = bytes + 36, sixteen = 16; const uint16_t one = 1, two = 2, four = 4, bits = 16;
        FILE* f = std::fopen((std::string(argv[1]) + "/plugin beat " + std::to_string(n) + ".wav").c_str(), "wb"); std::fwrite("RIFF", 1, 4, f); std::fwrite(&all, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f); std::fwrite(&sixteen, 4, 1, f); std::fwrite(&one, 2, 1, f); std::fwrite(&two, 2, 1, f); std::fwrite(&rate, 4, 1, f); std::fwrite(&per, 4, 1, f); std::fwrite(&four, 2, 1, f); std::fwrite(&bits, 2, 1, f); std::fwrite("data", 1, 4, f); std::fwrite(&bytes, 4, 1, f); std::fwrite(pcm.data(), 2, pcm.size(), f); std::fclose(f);
    }
    std::printf("%d failures\n", fails); return fails;
}
