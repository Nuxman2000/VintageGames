// breakout_music.h - endless music for Break Beat Box. It is composed while you play and does not run in a loop.
//
//   song      6 parts of 8 bars (about 100 s): own key, chords, bass line, beat, sounds and two themes
//   part      I introduction, A first theme, B second theme, C quiet break; a theme that comes back is varied
//   next song a neighbouring key, everything else is new
//
// The same seed always gives the same music. A part is prepared in small steps (work()) while the one before it plays,
// as three layers: beat and bass, harmony, melody. Everything is calculated, no recordings.
#pragma once
#include "synth.h"

namespace breakout {

constexpr double kMusicBpm = 114.0;
constexpr int    kPartBars = 8, kSongParts = 6;

class Endless : public Synth
{
public:
    std::vector<float> out[3][2];                         // layer, side
    int length() const { return n_; }                     // with the tail that rings into the next part
    static double partSeconds() { return kPartBars * 16 * 60.0 / kMusicBpm / 4; }

    // The five notes that fit now (for the sounds of the blocks), lowest first, MIDI
    void tones(uint32_t seed, int part, int bar, int* five) { plan(seed, part / kSongParts); const int d = chordOf(form_[part % kSongParts], bar); const int k[5] = { 0, 2, 4, 6, 7 }; for (int i = 0; i < 5; ++i) five[i] = degree(d + k[i], 57); }
    int key() const { return key_; }

    void begin(uint32_t seed, int part)
    {
        step_ = 60.0 / kMusicBpm / 4 * kRate; n_ = (int)(kPartBars * 16 * step_ + 2.6 * kRate); bars_ = kPartBars;
        for (Bus* b : { &drum_, &bass_, &chord_, &lead_ }) { b->l.assign((size_t)n_, 0); b->r.assign((size_t)n_, 0); }
        duck_.assign((size_t)n_, 1.0f); for (auto& l : out) for (auto& s : l) s.assign((size_t)n_, 0);
        plan(seed, part / kSongParts); compose(seed, part); next_ = 0; mixed_ = 0; from_ = 0; mixReset();
    }
    // Some more of it; true when the part is ready. One call is about 1 ms on a PC
    bool work()
    {
        if (next_ < events_.size()) { for (int k = 0, cost = 0; next_ < events_.size() && cost < 40000 && k < 40; ++k) { const Event& e = events_[next_++]; play(e); cost += e.kind == 0 ? (int)((e.len * step_ + e.patch.r * kRate)) * (e.patch.uni + 1) : 9000; } return false; }
        if (mixed_ < n_) mixSome(30000);
        return mixed_ >= n_;
    }

    struct Event { int kind; double at, len; float midi; Patch patch; float loud, pan; int layer; };      // kind 0 note, 1 kick, 2 snare, 3 hat, 4 open hat, 5 clap, 6 crash, 7 tom, 8 riser
    const std::vector<Event>& events() const { return events_; }
    bool inKey(int midi) const { for (int i = 0; i < 7; ++i) if ((key_ + kMode[mode_][i]) % 12 == midi % 12) return true; return false; }

private:
    static constexpr int kMode[3][7] = { { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 2, 4, 5, 7, 9, 11 } };      // minor, dorian, major
    std::vector<Event> events_; size_t next_ = 0; int mixed_ = 0;
    uint32_t dice_ = 1;
    float chance() { dice_ = dice_ * 1664525u + 1013904223u; return (float)(dice_ >> 8) / 16777216.0f; }
    int   pick(int n) { return (int)(chance() * (float)n); }
    void  deal(uint32_t seed, int a, int b) { dice_ = seed * 2654435761u + (uint32_t)a * 97531u * 1031u + (uint32_t)b * 7919u + 5; for (int i = 0; i < 5; ++i) chance(); }

    // --- what a song is made of
    struct Bar { signed char step[8]; signed char len[8]; int n; };
    int key_ = 9, mode_ = 0, chords_[3][4] = {}, bassLine_[2] = {}, beat_[2] = {}, comp_[2] = {}, arp_ = 0, leadSound_[2] = {}, chordSound_ = 0, bassSound_ = 0, start_[2] = {};
    float swing_ = 0; const char* form_ = "IABACB"; Bar theme_[2][4] = {};

    void plan(uint32_t seed, int song)
    {
        static const int kMinor[10][4] = { { 0, 5, 2, 6 }, { 0, 3, 6, 2 }, { 0, 6, 5, 6 }, { 5, 6, 0, 0 }, { 0, 2, 3, 5 }, { 3, 0, 6, 5 }, { 0, 5, 3, 4 }, { 0, 0, 3, 5 }, { 5, 3, 0, 6 }, { 0, 4, 5, 3 } };
        static const int kDorian[6][4] = { { 0, 3, 0, 3 }, { 0, 3, 2, 6 }, { 0, 6, 3, 0 }, { 0, 2, 3, 3 }, { 2, 3, 0, 0 }, { 0, 4, 3, 6 } };
        static const int kMajor[8][4] = { { 0, 4, 5, 3 }, { 3, 4, 2, 5 }, { 0, 5, 3, 4 }, { 3, 0, 4, 5 }, { 0, 2, 3, 4 }, { 5, 3, 0, 4 }, { 3, 4, 5, 5 }, { 1, 4, 0, 5 } };
        static const char* const kForm[6] = { "IABACB", "IABCAB", "IAACBA", "ABACBB", "IABBCA", "ACABAB" };
        deal(seed, 0, -1); key_ = pick(12); static const int kMove[6] = { 5, 7, 3, 9, 2, 10 };
        for (int s = 1; s <= song; ++s) { deal(seed, s, -2); key_ = (key_ + kMove[pick(6)]) % 12; }
        deal(seed, song, 0); mode_ = pick(5); mode_ = mode_ < 2 ? 0 : mode_ < 4 ? 1 : 2; form_ = song == 0 ? kForm[pick(3)] : kForm[pick(6)];
        const int most = mode_ == 0 ? 10 : mode_ == 1 ? 6 : 8; int a = pick(most), b = (a + 1 + pick(most - 1)) % most, c = pick(most);
        for (int i = 0; i < 4; ++i) { const auto& p = mode_ == 0 ? kMinor : mode_ == 1 ? kDorian : kMajor; chords_[0][i] = p[a][i]; chords_[1][i] = p[b][i]; chords_[2][i] = p[c][i]; }
        bassLine_[0] = pick(kLines); bassLine_[1] = (bassLine_[0] + 1 + pick(kLines - 1)) % kLines; beat_[0] = pick(kBeats); beat_[1] = (beat_[0] + 1 + pick(kBeats - 1)) % kBeats; comp_[0] = pick(kComps); comp_[1] = (comp_[0] + 1 + pick(kComps - 1)) % kComps;
        arp_ = pick(6); leadSound_[0] = pick(5); leadSound_[1] = (leadSound_[0] + 1 + pick(4)) % 5; chordSound_ = pick(4); bassSound_ = pick(3); swing_ = pick(3) * 0.13f;
        for (int t = 0; t < 2; ++t) { start_[t] = 7 + pick(4) + 2 * t; Bar m = motif(), n = motif(), e = motif(true); theme_[t][0] = m; theme_[t][1] = n; theme_[t][2] = pick(3) ? m : vary(m); theme_[t][3] = e; }
    }
    // one bar of a melody: lengths in sixteenths (negative = rest) and steps along the scale
    Bar motif(bool end = false)
    {
        static const signed char kRhythm[14][8] = { { 3, 3, 4, 2, 4 }, { 2, 2, 4, 2, 2, 4 }, { 6, 2, 4, 4 }, { -2, 2, 2, 2, 4, 4 }, { 3, 3, 2, 4, 4 }, { 4, 2, 2, 3, 3, 2 }, { -4, 2, 2, 4, 4 }, { 2, 4, 2, 2, 4, -2 }, { 3, 1, 4, 3, 1, 4 }, { 6, 6, 4 }, { -2, 4, 4, 2, 4 }, { 2, 2, 2, 2, 6, 2 }, { 4, 4, 3, 3, 2 }, { 3, 5, 4, 4 } };
        static const signed char kEnd[6][8] = { { 4, 12 }, { 2, 2, 8, -4 }, { 3, 3, 10 }, { 6, 10 }, { 4, 4, 8 }, { 2, 2, 4, 8 } };
        Bar b{}; const signed char* r = end ? kEnd[pick(6)] : kRhythm[pick(14)]; int last = 0;
        for (; b.n < 8 && r[b.n]; ++b.n) { static const signed char kStep[10] = { 1, -1, 1, -1, 2, -2, 0, 1, -1, 3 }; int s = kStep[pick(10)]; if (last > 2 || last < -2) s = last > 0 ? -1 : 1; b.len[b.n] = r[b.n]; b.step[b.n] = (signed char)s; last = s; }
        return b;
    }
    Bar vary(Bar b) { const int way = pick(4); if (way == 0) b.step[pick(b.n)] = (signed char)(pick(2) ? 2 : -2); else if (way == 1) for (int i = 0; i < b.n; ++i) b.step[i] = (signed char)-b.step[i]; else if (way == 2) { for (int i = 0; i < b.n && b.n < 8; ++i) if (b.len[i] >= 4) { for (int k = b.n; k > i; --k) { b.len[k] = b.len[k - 1]; b.step[k] = b.step[k - 1]; } b.len[i + 1] = (signed char)(b.len[i] / 2); b.len[i] = (signed char)(b.len[i] - b.len[i + 1]); b.step[i + 1] = 1; ++b.n; break; } } else { const Bar m = motif(); b = m; } return b; }

    int degree(int d, int low) const { const int o = (d + 70) / 7 - 10, m = ((d % 7) + 7) % 7; int base = low + ((key_ - low) % 12 + 12) % 12; return base + 12 * o + kMode[mode_][m]; }      // d-th note of the scale above the key note from low on
    int chordOf(char part, int bar) const { return chords_[part == 'B' ? 1 : part == 'C' ? 2 : 0][bar % 4]; }

    static constexpr int kLines = 9, kBeats = 7, kComps = 8;
    double sw(int i) const { return i + (i & 1 ? swing_ : 0); }
    void add(int kind, double at, float loud, double len = 0, float midi = 0, const Patch& p = Patch(), float pan = 0, int layer = 0) { events_.push_back({ kind, at, len, midi, p, loud, pan, layer }); }

    void compose(uint32_t seed, int part)
    {
        static const char* const kLine[kLines] = { "r..r..o.r.5.7.o.", "r.....r.r..r5.7.", "r.ro.r.r.or.5.7.", "r...r..r..r.7.5.", "r..rr..o..r.o.5.", "r.r...o.r.r.7.o.", "r..o..r..o..r.57", "r.....5.r...7.5.", "rr.o..r.r..o7.5." };
        static const struct { const char *k, *s, *h, *o; } kBeat[kBeats] = { { "x..o..x.x.......", "....x..o....x..o", "x.x.x.x.x.x.x.x.", "................" }, { "x.x.......xx....", "....x..o.o..x...", "xox.xox.xox.xox.", "..............x." }, { "x..x..x...x.....", "....x.......x.o.", "x.xxx.x.x.xxx.x.", "................" }, { "x.....x.x..x....", "....x.......x...", "xoxoxoxoxoxoxoxo", "......x........." },
                                                                         { "x...x...x...x...", "....x.......x..o", "..x...x...x...x.", "..x...x...x...x." }, { "x.o...x...x..x..", "....x..o.o..x...", "x.x.x.x.x.x.x.x.", "..........x....." }, { "x......xx.x.....", "....x.......x..o", "x.xox.xox.xox.xo", "................" } };
        static const char* const kComp[kComps] = { "x..x..x...x.x...", "..x...x...x..x..", "x...............", "x.....x...x.....", "..x..x....x..x..", "x..x....x..x....", "x.......x.......", "....x..x....x..." };
        static const Patch kChord[4] = { { 2, 2, 7, 900, 2600, 0.20f, 0.05f, 0.003f, 0.55f, 0.12f, 0.12f, 0.9f, 0, 0 }, { 0, 5, 17, 500, 1500, 0.25f, 0.10f, 0.02f, 0.5f, 0.6f, 0.25f, 0, 0, 0 }, { 1, 2, 9, 500, 2400, 0.10f, 0.30f, 0.002f, 0.2f, 0.12f, 0.12f, 0, 0, 0 }, { 0, 4, 12, 420, 2600, 0.12f, 0.35f, 0.003f, 0.25f, 0.2f, 0.14f, 0.6f, 0, 0 } };
        static const Patch kBass[3] = { { 0, 1, 0, 200, 900, 0.09f, 0.30f, 0.003f, 0.25f, 0.55f, 0.03f, 1.6f, 0, 0.012f }, { 2, 1, 0, 700, 500, 0.08f, 0.1f, 0.003f, 0.35f, 0.65f, 0.03f, 1.8f, 0, 0.015f }, { 1, 2, 8, 170, 1400, 0.07f, 0.55f, 0.003f, 0.18f, 0.45f, 0.03f, 1.4f, 0, 0 } };
        static const Patch kLead[5] = { { 2, 1, 0, 3500, 0, 0.2f, 0, 0.008f, 0.7f, 0.65f, 0.12f, 1.1f, 0.006f, 0.03f }, { 1, 2, 8, 1300, 1800, 0.18f, 0.2f, 0.006f, 0.4f, 0.55f, 0.10f, 0, 0.006f, 0.02f }, { 0, 3, 11, 1100, 2200, 0.30f, 0.25f, 0.01f, 0.5f, 0.6f, 0.14f, 0.6f, 0.007f, 0.035f }, { 2, 2, 12, 6000, 0, 0.2f, 0, 0.002f, 0.32f, 0.05f, 0.20f, 0, 0, 0 }, { 1, 1, 0, 900, 3000, 0.07f, 0.45f, 0.003f, 0.22f, 0.25f, 0.10f, 0.8f, 0, 0 } };
        const char p = form_[part % kSongParts]; const int inSong = part % kSongParts, second = p == 'B' ? 1 : 0; int before = 0; for (int i = 0; i < inSong; ++i) before += form_[i] == p;
        const char after = inSong + 1 < kSongParts ? form_[inSong + 1] : 'I'; events_.clear(); deal(seed, part / kSongParts, 100 + inSong);
        const int beat = p == 'B' ? beat_[1] : beat_[0], line = before && pick(2) ? pick(kLines) : bassLine_[second], comp = before && pick(3) == 0 ? pick(kComps) : comp_[second]; const bool arpOn = p == 'C' || (arp_ + inSong) % 3 != 0;
        for (int bar = 0; bar < kPartBars; ++bar)
        {
            const double t = bar * 16; const int d = chordOf(p, bar), root = degree(d, 0) % 12, low = 28 + ((root - 28) % 12 + 12) % 12; const bool last = bar == kPartBars - 1, turn = bar % 4 == 3;
            // beat: thin at first, away in the break; small differences in every bar, a fill at the end
            const bool thin = (p == 'I' && bar < 4) || p == 'C'; const auto& b = kBeat[beat];
            for (int i = 0; i < 16; ++i)
            {
                const double at = t + sw(i); const bool fillNow = last && i >= 8 && p != 'C';
                if (!(p == 'C' && bar < 6) && !(p == 'I' && bar < 2) && !fillNow) { char k = b.k[i]; if (turn && k == '.' && i > 8 && (i & 1) == 0 && chance() < 0.18f) k = 'o'; if (k != '.') add(1, at, k == 'x' ? 0.78f : 0.5f); }
                if (!thin && !fillNow) { char s = b.s[i]; if (s == '.' && chance() < 0.05f) s = 'o'; if (s != '.') { add(2, at, s == 'x' ? 0.62f : 0.17f); if (s == 'x' && p == 'B') add(5, at, 0.30f); } }
                if (!(p == 'I' && bar < 1)) { if (b.h[i] != '.' && chance() > 0.06f) add(3, at, (b.h[i] == 'x' ? 0.40f : 0.22f) * (thin ? 0.7f : 1) * (0.85f + 0.3f * chance())); if (b.o[i] != '.' && !thin) add(4, at, 0.34f); }
            }
            if (last && p != 'C') { static const float f[4] = { 200, 160, 125, 95 }; const int way = pick(4); for (int i = 0; i < 8; ++i) { if (way == 0 || (way == 1 && i % 2 == 0)) add(7, t + 8 + i, 0.55f, 0, f[i / 2], Patch(), i / 5.0f - 0.7f); if (way == 2 && (i > 3 || i % 2 == 0)) add(2, t + 8 + i, 0.16f + 0.055f * i); if (way == 3 && (i == 0 || i == 3 || i == 6)) { add(1, t + 8 + i, 0.7f); add(2, t + 8 + i, 0.4f); } } }
            if (bar == 0 && p != 'I') add(6, t, p == 'C' ? 0.35f : 0.55f);
            if (last && (p == 'C' || after == 'B')) add(8, t, 0.35f, 16);
            // bass
            if (!(p == 'I' && bar < 2)) for (int i = 0; i < 16; ++i)
            {
                char c = p == 'C' ? (i == 0 ? 'r' : bar % 2 && i == 10 ? '5' : '.') : kLine[line][i]; if (c == '.') continue; if (p != 'C' && i > 7 && chance() < 0.10f) c = 'o';
                int n = 1; while (i + n < 16 && kLine[line][i + n] == '.' && n < 6) ++n; const int deg = c == '5' ? 4 : c == '7' ? 6 : 0; int m = low; if (c == 'o') m += 12; else if (deg) { m = degree(d + deg, 0) % 12; m = low + ((m - low) % 12 + 12) % 12; }
                add(0, t + sw(i), 0.50f, p == 'C' ? (i ? 5 : 8) : n * 0.86, (float)m, kBass[bassSound_], 0, 0);
            }
            // harmony: third, fifth, seventh, and the root where it does not rub
            int v[4], nv = 0; for (int k : { 2, 4, 6 }) v[nv++] = degree(d + k, 0) % 12; if ((v[2] - root + 12) % 12 != 11) v[nv++] = root;
            const char* c = p == 'C' ? kComp[2] : kComp[comp]; for (int i = 0; i < 16; ++i) if (c[i] == 'x') { int n = 1; while (i + n < 16 && c[i + n] == '.') ++n; const bool pad = chordSound_ == 1 || p == 'C'; for (int k = 0; k < nv; ++k) add(0, t + sw(i), (p == 'C' ? 0.17f : 0.15f) * (pad ? 0.8f : 1), pad ? n * 0.97 : (n < 4 ? n * 0.9 : 3.6), (float)(55 + ((v[k] - 55) % 12 + 12) % 12), kChord[p == 'C' ? 1 : chordSound_], (k - 1.5f) * 0.35f, 1); }
            if (arpOn && !(p == 'I' && bar < 4)) { static const char* const kRun[6] = { "x.x.x.x.x.x.x.x.", "xx.xx.xx.xx.xx.x", "x..x..x..x..x.x.", "..x...x...x...x.", "xxxxxxxxxxxxxxxx", "x.xx..x.x.xx..x." }; static const int kUp[6][4] = { { 0, 1, 2, 3 }, { 3, 2, 1, 0 }, { 0, 2, 1, 3 }, { 0, 1, 2, 1 }, { 2, 0, 3, 1 }, { 0, 3, 1, 2 } };
                static const Patch run = { 1, 1, 0, 900, 2600, 0.05f, 0.35f, 0.002f, 0.09f, 0.06f, 0.08f, 0, 0, 0 }; int n = bar; for (int i = 0; i < 16; ++i) if (kRun[arp_][i] == 'x') { const int k = kUp[(arp_ + inSong) % 6][n++ % 4]; add(0, t + sw(i), 0.085f * (0.8f + 0.4f * chance()), 0.8, (float)(67 + ((v[k % nv] - 67) % 12 + 12) % 12 + (i % 8 > 5 ? 12 : 0)), run, i & 1 ? 0.6f : -0.6f, 1); } }
        }
        // melody: four bars that ask, four that answer
        if (p == 'A' || p == 'B' || (p == 'I' && pick(2)))
        {
            int at = start_[second]; const Patch& sound = kLead[leadSound_[second]]; const int quiet = p == 'I' ? 4 : 0, up = leadSound_[second] == 3 ? 60 : 55;
            for (int bar = quiet; bar < kPartBars; ++bar)
            {
                Bar m = theme_[second][bar % 4]; if ((before || bar > 3) && pick(100) < 28 + 14 * before && bar % 4 != 0) m = vary(m);
                const int d = chordOf(p, bar); double t = bar * 16; int pos = 0; if (bar % 4 == 0) at = start_[second];
                for (int i = 0; i < m.n && pos < 16; ++i)
                {
                    const int len = m.len[i] < 0 ? -m.len[i] : m.len[i]; if (m.len[i] > 0)
                    {
                        at += m.step[i]; if (at > 14) at -= 3; if (at < 5) at += 3;
                        const bool strong = pos % 8 == 0 || len >= 4 || (bar == 7 && i == m.n - 1); if (strong) { int best = at, far = 99; for (int k = at - 2; k <= at + 2; ++k) { const int r = (((k - d) % 7) + 7) % 7; const int x = std::abs(k - at) * 2 + (k < at); if ((r == 0 || r == 2 || r == 4) && x < far) { far = x; best = k; } } at = best; }
                        add(0, t + sw(pos), 0.25f * (pos % 4 == 0 ? 1 : 0.86f), len * 0.93, (float)(degree(at, up) > 93 ? degree(at, up) - 12 : degree(at, up)), sound, 0.08f, 2);
                        if (p == 'B' && before && len >= 4) add(0, t + sw(pos), 0.09f, len * 0.93, (float)degree(at - 2, up), sound, -0.35f, 2);      // second voice below
                    }
                    pos += len;
                }
            }
        }
    }

    void play(const Event& e)
    {
        switch (e.kind) { case 0: note(e.layer == 0 ? bass_ : e.layer == 1 ? chord_ : lead_, e.at, e.len, e.midi, e.patch, e.loud, e.pan); break; case 1: kick(e.at, e.loud); break; case 2: snare(e.at, e.loud); break; case 3: hat(e.at, e.loud); break; case 4: hat(e.at, e.loud, true); break; case 5: clap(e.at, e.loud); break; case 6: crash(e.at, e.loud); break; case 7: tom(e.at, e.midi, e.loud, e.pan); break; default: riser(e.at, e.len, e.loud); }
    }

    // --- echo and room for harmony (0) and melody (1), in slices
    std::vector<float> echo_[2][2], net_[2][4]; int ea_[2] = {}, eb_[2] = {}, na_[2][4] = {}; float el_[2][2] = {}, nl_[2][4] = {}, hi_[3][2] = {};
    void mixReset()
    {
        static const int len[4] = { 1687, 2053, 2389, 2777 }; for (int s = 0; s < 2; ++s) { echo_[s][0].assign((size_t)(3 * step_), 0); echo_[s][1].assign((size_t)(6 * step_), 0); ea_[s] = eb_[s] = 0; el_[s][0] = el_[s][1] = 0; for (int j = 0; j < 4; ++j) { net_[s][j].assign((size_t)len[j], 0); na_[s][j] = 0; nl_[s][j] = 0; } }
        for (auto& h : hi_) h[0] = h[1] = 0;
    }
    void mixSome(int count)
    {
        const int end = mixed_ + count < n_ ? mixed_ + count : n_; const float bright = 1 - std::exp(-6.2831853f * 2600 / kRate);
        for (int i = mixed_; i < end; ++i)
        {
            const size_t k = (size_t)i; const float d = 0.35f + 0.65f * duck_[k]; float x[3][2] = { { drum_.l[k] + bass_.l[k] * d, drum_.r[k] + bass_.r[k] * d }, { chord_.l[k] * d, chord_.r[k] * d }, { lead_.l[k], lead_.r[k] } };
            for (int s = 0; s < 2; ++s)
            {
                const float in = s ? 0.55f : 0.35f, l = x[s + 1][0] * in, r = x[s + 1][1] * in, a = echo_[s][0][(size_t)ea_[s]], b = echo_[s][1][(size_t)eb_[s]]; el_[s][0] += (a - el_[s][0]) * 0.3f; el_[s][1] += (b - el_[s][1]) * 0.3f;
                echo_[s][0][(size_t)ea_[s]] = l + el_[s][1] * 0.30f; echo_[s][1][(size_t)eb_[s]] = r + el_[s][0] * 0.30f; if (++ea_[s] == (int)echo_[s][0].size()) ea_[s] = 0; if (++eb_[s] == (int)echo_[s][1].size()) eb_[s] = 0;
                float o[4], sum = 0; for (int j = 0; j < 4; ++j) { nl_[s][j] += (net_[s][j][(size_t)na_[s][j]] - nl_[s][j]) * 0.42f; o[j] = nl_[s][j]; sum += o[j]; }
                const float put[4] = { l + a * 0.3f, r + b * 0.3f, l, r }; for (int j = 0; j < 4; ++j) { net_[s][j][(size_t)na_[s][j]] = put[j] * 0.5f + (o[j] - sum * 0.5f) * 0.80f; if (++na_[s][j] == (int)net_[s][j].size()) na_[s][j] = 0; }
                x[s + 1][0] += a * 0.38f + (o[0] + o[2]) * 0.34f; x[s + 1][1] += b * 0.38f + (o[1] + o[3]) * 0.34f;
            }
            const float fade = i > n_ - 8000 ? (float)(n_ - i) / 8000 : 1;
            for (int s = 0; s < 3; ++s) for (int c = 0; c < 2; ++c) { float& h = hi_[s][c]; h += (x[s][c] - h) * bright; out[s][c][k] = std::tanh((x[s][c] + 0.8f * (x[s][c] - h)) * (s == 0 ? 0.58f : s == 1 ? 1.15f : 1.35f)) * fade; }
        }
        mixed_ = end;
    }
};

} // namespace breakout
