// Listening sample, no test: how hits could play the track. An argument is a folder.
// The tune always runs along silently, a hit opens it for a while; bumpers sound on the next sixteenth; new layers begin with a bar.
#include "beat.h"
#include <algorithm>
#include <cstdio>
#include <string>
int main(int argc, char** argv)
{
    if (argc < 2) return 1;
    const float sr = 44100, dt = 88 / sr; const char* names[2] = { "Boom Bap", "Electro" };
    for (int n = 0; n < beat::kStyles; ++n)
    {
        const beat::Style& s = beat::kStyle[n]; const double bar = 240.0 / s.bpm; beat::Track t; t.prepare(sr); beat::Drums hits; hits.prepare(sr);
        uint32_t seed = 77; auto random = [&] { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8) / 16777216.0f; };
        std::vector<int16_t> pcm; double open = 0, next = 0.7; int layers = 2, waiting = -1, last = -1; const long total = (long)(16 * bar * sr);
        for (long i = 0; i < total; ++i)
        {
            const double now = i / sr; const int b = (int)(now / bar);
            if (i % 88 == 0)
            {
                if (now > next)                                     // the ball hits something: mostly bumpers, now and then a target or a ramp
                {
                    const float r = random(); const double beatLen = bar / 4;
                    if (r < 0.6f) waiting = (int)(random() * 3); else open = std::max(open, now + (r < 0.85f ? 2 * beatLen : 2 * bar));
                    next = now + 0.25 + 1.1 * random() * random() * 2;
                }
                layers = std::min(5, 2 + b / 3);                    // kick and hat from the start, then clap, bass, chords
                float loud[6]; for (int k = 0; k < 5; ++k) loud[k] = k < layers ? 1.0f : 0.0f; loud[5] = now < open || b >= 12 ? 1.0f : 0.0f;
                t.step(s, s.bpm, dt, loud, b >= 14);
                if (t.shown != last) { last = t.shown; if (waiting == 0) hits.hitKick(0.7f); if (waiting == 1) hits.hitClap(0.4f); if (waiting == 2) hits.open = 0.25f; waiting = -1; }
            }
            float l, r; t.next(l, r); const float h = hits.next(), end = (float)std::min(1.0, (total - i) / (1.0 * sr));
            pcm.push_back((int16_t)std::lround(std::tanh((l + h) * 0.8f) * 26000 * end)); pcm.push_back((int16_t)std::lround(std::tanh((r + h) * 0.8f) * 26000 * end));
        }
        const uint32_t bytes = (uint32_t)pcm.size() * 2, rate = 44100, per = rate * 4, all = bytes + 36, sixteen = 16; const uint16_t one = 1, two = 2, four = 4, bits = 16;
        FILE* f = std::fopen((std::string(argv[1]) + "/Flipper 3 Melodie " + names[n] + ".wav").c_str(), "wb"); if (!f) return 1;
        std::fwrite("RIFF", 1, 4, f); std::fwrite(&all, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f); std::fwrite(&sixteen, 4, 1, f); std::fwrite(&one, 2, 1, f); std::fwrite(&two, 2, 1, f); std::fwrite(&rate, 4, 1, f); std::fwrite(&per, 4, 1, f); std::fwrite(&four, 2, 1, f); std::fwrite(&bits, 2, 1, f); std::fwrite("data", 1, 4, f); std::fwrite(&bytes, 4, 1, f); std::fwrite(pcm.data(), 2, pcm.size(), f); std::fclose(f);
        std::printf("%s %.1f s\n", names[n], total / sr);
    }
}
