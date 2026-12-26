// beat.h - the track of the pinball table: six layers (kick, hat, clap, bass, chords, lead) in two styles.
//
// Signal flow:  place in the bar -> step() starts notes -> drums ---------------------------> left / right
//                                                      \-> bass, chords, lead (oscillator -> two low-passes) -^
//                                                                  \-> echo of three sixteenths --------------^
// A second drum set plays the bumpers of the table; Scratch is the record that is moved by hand.
// step() is called every 2 ms, next() for every sample. All sounds are made here, there are no recordings.
// The patterns are in beat_table.h, written by art/pinball_beat.py. No allocation after prepare().

#ifndef BEAT_H
#define BEAT_H

#include "beat_table.h"

#include <cmath>
#include <cstdint>
#include <vector>

namespace beat {

// Kick: a falling sine; clap: three quick bursts of noise; hats: bright noise; tom and conga: a short sine that falls a little
struct Drums
{
    float kick = 0.0f, clap = 0.0f, hat = 0.0f, open = 0.0f, skin = 0.0f;           // loudness that is left
    int   kind = 0;                             // the kick: 0 club, 1 felt (soft, short, no click), 2 brush (a swish, no lows)

    void prepare(float sr)
    {
        sr_ = sr;
        kickFade_ = std::exp(-1.0f / (0.11f * sr));
        feltFade_ = std::exp(-1.0f / (0.075f * sr));
        brushFade_ = std::exp(-1.0f / (0.045f * sr));
        rise_ = 1.0f / (0.006f * sr);
        clapFade_ = std::exp(-1.0f / (0.045f * sr));
        hatFade_  = std::exp(-1.0f / (0.016f * sr));
        openFade_ = std::exp(-1.0f / (0.07f * sr));
        skinFade_ = std::exp(-1.0f / (0.13f * sr));
        silence();
    }
    void silence() { kick = clap = hat = open = skin = 0.0f; }
    void hitKick(float loud) { up_ = 0.0f; kick = loud; peak_ = loud > 0.0f ? 1.0f / loud : 0.0f; phase_ = 0.0f; }
    void hitClap(float loud) { clap = clapLoud_ = loud; count_ = 0; }

    void hitSkin(float hz, float loud) { skin = loud; skinPeak_ = loud > 0.0f ? 1.0f / loud : 0.0f; skinHz_ = hz; skinPhase_ = 0.0f; }

    float next()
    {
        if (kick == 0.0f && clap == 0.0f && hat == 0.0f && open == 0.0f && skin == 0.0f) return 0.0f;
        noise_ = noise_ * 1664525u + 1013904223u;
        const float raw = (float)(noise_ >> 8) / 8388608.0f - 1.0f;
        low_ += (raw - low_) * 0.35f;
        float out = (raw - low_) * (hat + open);
        if (kick > 0.0f && kind == 2)
        {
            up_ = std::fmin(1.0f, up_ + rise_ * 0.4f);
            swish_ += (low_ - swish_) * 0.30f;
            out += swish_ * 0.55f * kick * up_;
            kick = kick > 0.001f ? kick * brushFade_ : 0.0f;
        }
        else if (kick > 0.0f && kind == 1)
        {
            const float e = kick * peak_;
            up_ = std::fmin(1.0f, up_ + rise_);
            phase_ += (58.0f + 38.0f * e * e) / sr_;
            if (phase_ >= 1.0f) phase_ -= 1.0f;
            const float x = 2.0f * phase_ - 1.0f;
            out -= 4.0f * x * (1.0f - std::fabs(x)) * kick * up_ * 0.36f;
            kick = kick > 0.001f ? kick * feltFade_ : 0.0f;
        }
        else if (kick > 0.0f)
        {
            const float e = kick * peak_;
            phase_ += (46.0f + 190.0f * e * e * e) / sr_;
            if (phase_ >= 1.0f) phase_ -= 1.0f;
            const float x = 2.0f * phase_ - 1.0f;                           // a parabola is close enough to a sine
            out -= 4.0f * x * (1.0f - std::fabs(x)) * kick;
            kick = kick > 0.001f ? kick * kickFade_ : 0.0f;
        }
        if (skin > 0.0f)
        {
            const float e = skin * skinPeak_;
            skinPhase_ += skinHz_ * (1.0f + 0.5f * e * e) / sr_;
            if (skinPhase_ >= 1.0f) skinPhase_ -= 1.0f;
            const float x = 2.0f * skinPhase_ - 1.0f;
            out -= 4.0f * x * (1.0f - std::fabs(x)) * skin;
            skin = skin > 0.001f ? skin * skinFade_ : 0.0f;
        }
        if (clap > 0.0f)
        {
            ++count_;
            const int burst = (int)(0.010f * sr_);
            if (count_ == burst || count_ == 2 * burst) clap = clapLoud_;
            out += low_ * 1.5f * clap;
            clap = clap > 0.001f ? clap * (count_ < 2 * burst ? clapFade_ * clapFade_ * clapFade_ : clapFade_) : 0.0f;
        }
        hat  = hat  > 0.001f ? hat  * hatFade_  : 0.0f;
        open = open > 0.001f ? open * openFade_ : 0.0f;
        return out;
    }

private:
    float sr_ = 44100.0f, kickFade_ = 0.999f, clapFade_ = 0.999f, hatFade_ = 0.999f, openFade_ = 0.999f, clapLoud_ = 0.0f, peak_ = 1.0f, phase_ = 0.0f, low_ = 0.0f;
    float feltFade_ = 0.999f, brushFade_ = 0.999f, rise_ = 0.01f, up_ = 0.0f, swish_ = 0.0f;
    float skinFade_ = 0.999f, skinPeak_ = 1.0f, skinHz_ = 110.0f, skinPhase_ = 0.0f;
    int   count_ = 0;
    uint32_t noise_ = 0x2545f491u;
};

// A hand moves the record to and fro. The faster it moves, the higher and louder is what lies under the needle: a buzzing
// voice and noise, both read from the PLACE on the record, so that they run backwards as well.
struct Scratch
{
    float speed = 0.0f;                         // -1 to 1 and more, set from outside

    void prepare(float sr) { sr_ = sr; smooth_ = 1.0f - std::exp(-1.0f / (0.004f * sr)); silence(); }
    void silence() { speed = now_ = low_ = out_ = 0.0f; }
    float next()
    {
        now_ += (speed - now_) * smooth_;
        const float fast = std::fabs(now_);
        if (fast < 0.002f && std::fabs(out_) < 1e-4f) { out_ = low_ = 0.0f; return 0.0f; }
        voice_ += now_ * 290.0f / sr_;
        voice_ -= std::floor(voice_);
        grain_ += fast * 5200.0f / sr_;
        if (grain_ >= 1.0f)
        {
            grain_ -= std::floor(grain_);
            noise_ = noise_ * 1664525u + 1013904223u;
            held_ = (float)(noise_ >> 8) / 8388608.0f - 1.0f;
        }
        const float x = 0.75f * (2.0f * voice_ - 1.0f) + (voice_ < 0.22f ? 0.5f : 0.0f) + 0.55f * held_;
        const float tone = std::fmin(0.9f, 0.08f + 0.35f * fast);
        low_ += (x - low_) * tone;
        out_ += (low_ - out_) * tone;
        return (out_ - 0.1f) * std::fmin(1.0f, 1.4f * fast);
    }

private:
    float sr_ = 44100.0f, smooth_ = 0.01f, now_ = 0.0f, voice_ = 0.0f, grain_ = 0.0f, held_ = 0.0f, low_ = 0.0f, out_ = 0.0f;
    uint32_t noise_ = 0x1357acd1u;
};

// The scratch solo: one bar, one stroke of the hand for each sixteenth; at the end the record is let go
constexpr signed char kStrokes[16] = { 1, -1, 1, -1, 1, 1, -1, 0, 1, -1, 1, -1, 1, -1, 1, 1 };
inline float strokeSpeed(float sixteenth)       // 0-16
{
    const int i = (int)sixteenth;
    if (i < 0 || i > 15) return 0.0f;
    const float x = 2.0f * (sixteenth - (float)i) - 1.0f;
    return (float)kStrokes[i] * 1.7f * (1.0f - x * x);
}

// The bells and the air of the table. Bells: a vibraphone, a round tone with a short bright start that swells slowly; notes can
// come later, so that a few of them make a run. Air: soft noise that swells and fades, rising or falling.
struct Lounge
{
    void prepare(float sr) { sr_ = sr; strike_ = std::exp(-1.0f / (0.05f * sr)); silence(); }
    void silence() { for (Note& n : note_) n.env = 0.0f; airLeft_ = 0; low_ = out_ = 0.0f; }

    void ring(float hz, float later, float loud, float decay)
    {
        Note* n = &note_[0];                    // the one that is quietest
        for (Note& x : note_) if (x.env < n->env) n = &x;
        n->step = hz / sr_;
        n->wait = (int)(later * sr_);
        n->env = loud;
        n->bright = 0.35f * loud;
        n->fade = std::exp(-1.0f / (decay * sr_));
        n->up = 0.0f;
    }
    // Loudness, seconds, brightness at the beginning and at the end (0-1)
    void air(float loud, float seconds, float from, float to)
    {
        airLeft_ = airAll_ = (int)(seconds * sr_) + 1;
        airLoud_ = loud;
        from_ = from;
        to_ = to;
    }

    void next(float& l, float& r)
    {
        wave_ += 5.2f / sr_;
        if (wave_ >= 1.0f) wave_ -= 1.0f;
        const float swell = sine(wave_);
        for (int i = 0; i < kNotes; ++i)
        {
            Note& n = note_[i];
            if (n.env <= 0.0f) continue;
            if (n.wait > 0) { --n.wait; continue; }
            n.phase += n.step;
            if (n.phase >= 1.0f) n.phase -= 1.0f;
            n.high += 4.0f * n.step;
            if (n.high >= 1.0f) n.high -= std::floor(n.high);
            n.up = std::fmin(1.0f, n.up + 250.0f / sr_);
            const float x = (sine(n.phase) * n.env + sine(n.high) * n.bright) * n.up * (1.0f + 0.18f * swell);
            n.env = n.env > 0.003f ? n.env * n.fade : 0.0f;
            n.bright *= strike_;
            const float side = 0.35f * (float)(i % 3);
            l += x * (1.0f - side);
            r += x * (0.3f + side);
        }
        if (airLeft_ <= 0) return;
        const float t = 1.0f - (float)airLeft_-- / (float)airAll_, tone = from_ + (to_ - from_) * t;
        noise_ = noise_ * 1664525u + 1013904223u;
        low_ += ((float)(noise_ >> 8) / 8388608.0f - 1.0f - low_) * tone;
        out_ += (low_ - out_) * tone;
        const float a = out_ * airLoud_ * 4.0f * t * (1.0f - t);
        l += a;
        r += a;
    }

private:
    static constexpr int kNotes = 12;
    struct Note { float step = 0.0f, phase = 0.0f, high = 0.0f, env = 0.0f, bright = 0.0f, fade = 1.0f, up = 0.0f; int wait = 0; } note_[kNotes];
    float sr_ = 44100.0f, strike_ = 0.999f, wave_ = 0.0f, low_ = 0.0f, out_ = 0.0f, airLoud_ = 0.0f, from_ = 0.1f, to_ = 0.1f;
    int   airLeft_ = 0, airAll_ = 1;
    uint32_t noise_ = 0x3f6b2a19u;

    static float sine(float p) { const float x = 2.0f * p - 1.0f; return -4.0f * x * (1.0f - std::fabs(x)); }
};

enum class Wave { Saw, Triangle, Pulse };

struct Voice
{
    void start(Wave kind, int note, float seconds, float decay, float cut, float loud, float sr)
    {
        kind_ = kind;
        step_ = 440.0f * std::pow(2.0f, (float)(note - 69) / 12.0f) / sr;
        fall_ = std::exp(-1.0f / (decay * sr));
        tone_ = 1.0f - std::exp(-6.2832f * cut / sr);
        env_ = loud;
        rise_ = 1.0f / (0.004f * sr);
        end_ = 1.0f / (0.02f * sr);
        up_ = 0.0f;
        left_ = (int)(seconds * sr);
    }
    void stop() { left_ = 0; out_ = low_ = 0.0f; }

    float next(float bend = 0.0f)
    {
        if (left_ <= 0) return 0.0f;
        --left_;
        phase_ += step_ * (1.0f + bend);
        if (phase_ >= 1.0f) phase_ -= 1.0f;
        float x;
        if (kind_ == Wave::Saw)
        {
            second_ += step_ * 1.006f;                                      // two saws, slightly apart
            if (second_ >= 1.0f) second_ -= 1.0f;
            x = 1.2f * phase_ + second_ - 1.1f;
        }
        else if (kind_ == Wave::Triangle) x = 2.0f * std::fabs(2.0f * phase_ - 1.0f) - 1.0f;
        else x = phase_ < 0.5f ? 0.7f : -0.7f;
        low_ += (x - low_) * tone_;
        out_ += (low_ - out_) * tone_;
        env_ *= fall_;
        up_ = std::fmin(1.0f, up_ + rise_);
        return out_ * env_ * up_ * std::fmin(1.0f, (float)left_ * end_);
    }

private:
    Wave  kind_ = Wave::Saw;
    float phase_ = 0.0f, second_ = 0.3f, step_ = 0.0f, fall_ = 1.0f, tone_ = 1.0f, env_ = 0.0f, rise_ = 1.0f, end_ = 1.0f, up_ = 0.0f, low_ = 0.0f, out_ = 0.0f;
    int   left_ = 0;
};

struct Track
{
    double at = 0.0;                            // place in the four bars, in sixteenths, 0-64
    int    shown = 0;                           // sixteenth that was started last, 0-15
    int    fill = 0;                            // sixteenths of a drum fill still to come
    float  level[kLayers] = {};                 // meters: 1 when a note of the layer starts, then falling

    void prepare(float sr)
    {
        sr_ = sr;
        drums_.prepare(sr);
        echo_.assign((size_t)(1.2f * sr) + 1, 0.0f);
        silence();
    }
    void silence()
    {
        drums_.silence();
        bass_.stop();
        lead_.stop();
        for (Voice& v : chord_) v.stop();
        for (float& x : echo_) x = 0.0f;
        for (float& x : level) x = 0.0f;
        last_ = -1;
        fill = 0;
        busy_ = 0;
    }
    int bar() const { return ((int)at >> 4) & 3; }
    void kickKind(int k) { drums_.kind = k; }

    // Moves on by dt. loud = loudness of each layer, 0-1; rich = a later verse: more hats, and the tune an octave higher, too
    void step(const Style& s, float bpm, float dt, const float (&loud)[kLayers], bool rich)
    {
        const float perSecond = bpm / 15.0f;
        at += perSecond * dt;
        for (float& x : level) x = x > 0.02f ? x * (1.0f - std::fmin(1.0f, dt / 0.22f)) : 0.0f;
        while (at >= 64.0) at -= 64.0;
        int now = (int)at;
        if ((now & 1) && at - now < s.swing) --now;                         // every second sixteenth comes late
        if (now == last_) return;
        last_ = now;
        const int i = now & 15, bar = (now >> 4) & 3, bit = 1 << i;
        const float len = 1.0f / perSecond;
        shown = i;
        echoAt_ = (int)(3.0f * len * sr_);
        busy_ = (int)(3.0f * sr_);
        const bool notes[kLayers] = { (s.kicks[bar & 1] & bit) != 0, (s.hats & bit) || (s.opens & bit) || rich, (s.claps & bit) != 0, s.bass[bar][i] > 0, (s.stabs & bit) != 0, s.tune[bar][i] > 0 };
        for (int k = 0; k < kLayers; ++k) if (notes[k] && loud[k] > 0.0f) level[k] = k == 1 && i % 4 != 0 ? 0.6f : 1.0f;
        if (loud[0] > 0.0f && (s.kicks[bar & 1] & bit)) drums_.hitKick(0.85f * loud[0]);
        if (loud[1] > 0.0f)
        {
            if ((s.hats & bit) || rich) drums_.hat = (i % 4 == 0 ? 0.24f : 0.15f) * loud[1] * (s.hats & bit ? 1.0f : 0.5f);
            if (s.opens & bit) drums_.open = 0.15f * loud[1];
        }
        if (loud[2] > 0.0f && (s.claps & bit)) drums_.hitClap(0.46f * loud[2]);
        if (loud[3] > 0.0f && s.bass[bar][i] > 0)
            bass_.start(s.warm ? Wave::Triangle : Wave::Saw, s.bass[bar][i], len * (s.warm ? 3.2f : 1.4f), s.warm ? 0.4f : 0.13f, s.warm ? 900.0f : 1500.0f, (s.warm ? 0.62f : 0.46f) * loud[3], sr_);
        if (loud[4] > 0.0f && (s.stabs & bit))
            for (int n = 0; n < 4; ++n)
                chord_[n].start(Wave::Saw, s.chord[bar][n], len * (s.warm ? 3.0f : 1.3f), s.warm ? 0.30f : 0.10f, s.warm ? 1500.0f : 3000.0f, 0.10f * loud[4], sr_);
        if (loud[5] > 0.0f && s.tune[bar][i] > 0)
        {
            leadAge_ = 0.0f;
            const float seconds = 1.05f * len * (float)s.length[bar][i], l = (s.warm ? 0.30f : 0.15f) * loud[5];
            lead_.start(s.warm ? Wave::Triangle : Wave::Pulse, s.tune[bar][i], seconds, 0.5f, 4000.0f, l, sr_);
            if (rich) high_.start(Wave::Triangle, s.tune[bar][i] + 12, seconds, 0.25f, 5000.0f, 0.4f * l, sr_);
        }
        if (fill > 0) { drums_.hitClap(0.20f + 0.08f * (float)(4 - fill)); --fill; }
    }

    void next(float& l, float& r)
    {
        l = r = 0.0f;
        if (busy_ <= 0) return;
        --busy_;
        const float d = drums_.next(), b = bass_.next();
        float cl = 0.0f, cr = 0.0f;
        for (int n = 0; n < 4; ++n) { const float x = chord_[n].next(); cl += n & 1 ? 0.6f * x : x; cr += n & 1 ? x : 0.6f * x; }
        leadAge_ += 1.0f / sr_;
        wave_ += 5.5f / sr_;
        if (wave_ >= 1.0f) wave_ -= 1.0f;
        const float swell = std::fmin(1.0f, std::fmax(0.0f, leadAge_ * 4.0f - 0.6f)), x = 2.0f * wave_ - 1.0f;
        const float m = lead_.next(0.006f * swell * 4.0f * x * (1.0f - std::fabs(x))) + high_.next();
        const size_t size = echo_.size();
        size_t from = write_ + size - (size_t)(echoAt_ < (int)size ? echoAt_ : (int)size - 1);
        if (from >= size) from -= size;
        const float e = echo_[from];
        echo_[write_] = 0.32f * m + 0.15f * (cl + cr) * 0.6f + 0.32f * e;
        if (++write_ >= size) write_ = 0;
        l = d + b + cl + m * 0.85f + e;
        r = d + b + cr + m + e * 0.6f;
    }

private:
    float  sr_ = 44100.0f, leadAge_ = 0.0f, wave_ = 0.0f;
    int    last_ = -1, echoAt_ = 1, busy_ = 0;
    size_t write_ = 0;
    Drums  drums_;
    Voice  bass_, chord_[4], lead_, high_;
    std::vector<float> echo_ = std::vector<float>(2, 0.0f);
};

} // namespace beat

#endif // BEAT_H
