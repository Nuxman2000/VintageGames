// live_games.h - the five games that are drawn live: Break Beat Box, Break Beat Box Duo, Beat Belt, Pinball and Astro Slay (since 5.0.0).
// VintageGames.cpp owns one LiveGames, gives it pads, wheels and time, and keeps the parameters ("live_...").
//
// Threads
//   audio thread    midi(), update(): pads, strip, wheel -> the game (steps of 2 ms) -> its sounds; copies of the game go into a queue (game_screen.h)
//   drawing thread  screen.paint(): follows the copies, draws, writes into the canvas of the page (screendraw.cpp)
//   watching thread load(): the pictures of a game when it is chosen for the first time; starts and stops the drawing (VintageGames::watchScreen)
//   music thread    calculate(): the music of Astro Slay and the endless music of the blocks (game_sound.h)
//
// Signal flow: noises + music of the game -> Volume -> soft limiter -> added to the output of the plugin
#pragma once
#include "mpc_plugin.h"
#include "game_screen.h"
#include "game_sound.h"
#include "games/duel_robot.h"

// Turns the places of one finger on the strip into movements: slow ones become smaller, fast ones larger
struct StripTouch
{
    bool down = false; float last = 0, speed = 0; uint32_t time = 0;
    float moved(float v, uint32_t now, float sr)
    {
        const float d = v - last, gap = (float)(uint32_t)(now - time) / sr, size = std::fabs(d); const bool fresh = !down || size > 0.2f || (gap > 0.3f && size > 0.04f);
        last = v; time = now; down = true; if (fresh) { speed = 0; return 0; }
        speed += 0.7f * (size / mpc::clamp(gap, 0.008f, 0.1f) - speed); const float t = mpc::clamp((speed - 0.25f) / 1.5f, 0.0f, 1.0f); return d * (0.95f + t * 1.45f);
    }
};

// Host: the plugin with its parameters. The numbers of the parameters come from its enum.
template <class Host> class LiveGames
{
public:
    explicit LiveGames(Host& host) : h_(host)
    {
        const uint32_t s = (uint32_t)std::chrono::steady_clock::now().time_since_epoch().count(); dice_ ^= s ^ s >> 13; endless_.seed(1 + dice_ % 100000);
        br_.chance = du_.chance = true; br_.code = 1 + dice_ % 9998; du_.code = 1 + (dice_ >> 7) % 9998;
    }

    // Which of the live games a number of "Game" is, -1 = none of them
    static int numberOf(int game) { switch (game) { case 1: return kBreak; case 3: return kBelt; case 4: return kDuo; case 5: return kPin; case 6: return kAstro; default: return -1; } }

    void prepare(float sr) { sr_ = sr; tick_ = std::max(1, (int)(sr_ * 0.002f)); noises_.prepare(sr_); pin_.prepare(sr_); belt_.prepare(sr_); }
    // Also runs right after a project was loaded: always begin with a stopped game
    void reset()
    {
        running_ = false; learn_ = 0; choose_ = false; release(); noises_.clear();
        for (int i = 0; i < 2; ++i) { seen_[i] = h_.get(kLvFingerL + i); knob_[i] = h_.get(knobOf(i)); turns_[i] = -1; owed_[i] = false; }
        for (int g = 0; g < kGames; ++g) best_[g] = std::max(best_[g], h_.getInt(kLvBest0 + g));
    }
    void settle() { h_.tell(kLvRun, 0); h_.tell(kLvLearn, 0); control_ = h_.getInt(kLvControl); }      // a loaded project opens stopped
    bool active() const { return h_.getBool(kLvRun) || h_.getBool(kLvLearn) || choose_; }              // it plays or asks something
    // The page was left
    void leave() { h_.tell(kLvRun, 0); h_.tell(kLvLearn, 0); running_ = false; learn_ = 0; choose_ = false; release(); saveBest(); }

    // --- audio thread
    void midi(const mpc::MidiEvent& m)
    {
        if (numberOf(h_.getInt(kGame)) != game_) follow();
        if (m.isNoteOn() || m.isNoteOff()) { pad(m.note(), m.isNoteOn()); return; }
        const bool two = twoPlayers();
        if (m.isController() && m.controller() == 1) h_.tell(kLvLeft, (float)m.controllerValue() / 1.27f);
        else if (m.isPitchBend())
        {
            const int b = m.pitchBend(); if (b >= -1 && b <= 0) { touch_.down = false; return; }      // the finger was lifted
            const float d = touch_.moved((float)(b + 8192) / 16383.0f, clock_ + (uint32_t)m.sampleOffset, sr_); const int p = two ? kLvRight : kLvLeft; if (d != 0) h_.tell(p, mpc::clamp(h_.get(p) + 100 * d * reach(), 0.0f, 100.0f));
        }
    }
    // Before the sound of a block: switches, Q-Links, finger. page: its page is open
    void update(float sec, bool page)
    {
        if (rest_ > 0) rest_ -= sec;
        follow(); if (page) { knobs(sec); fingers(sec); }
        if ((bestTime_ += sec) > 1) { bestTime_ = 0; saveBest(); }
    }
    // Plays n samples and adds the sound to l and r
    void render(float* outL, float* outR, int n)
    {
        const float gain = 1.65f * std::pow(10.0f, 0.05f * h_.get(kVolume)) * kLoudest;      // at the default volume as loud as Coast Run (measured by test/livetest.cpp)
        const float m = h_.get(kMusic); musicOn_ = h_.getBool(kLvMusic) && m > -39.5f; musicGain_ = std::pow(10.0f, 0.05f * (m + 10.0f)); pin_.loud = belt_.loud = musicGain_;
        for (int i = 0; i < n;)
        {
            if (until_ <= 0) { until_ = tick_; if (running_) step((float)tick_ / sr_); }
            const int k = std::min(std::min(n - i, until_), (int)kChunk); float l[kChunk] = {}, r[kChunk] = {}; sound(l, r, k);
            for (int j = 0; j < k; ++j) { volume_ += (gain - volume_) * 0.002f; if (outL) outL[i + j] += limited(l[j] * volume_); if (outR) outR[i + j] += limited(r[j] * volume_); }
            i += k; until_ -= k;
        }
        clock_ += (uint32_t)n;
        post((float)n / sr_);
    }
    // The Q-Links show what they turn on this page
    void takeKnobs() { for (int i = 0; i < 2; ++i) { turns_[i] = turnedBy(i); h_.tell(knobOf(i), place(turns_[i])); knob_[i] = h_.get(knobOf(i)); knobRest_[i] = 1; owed_[i] = false; } }

    // --- watching thread
    void load() { const int g = screen.game; if (!screen.ready(g)) screen.make(g); }
    // --- music thread: a little of the work; false if there is nothing to do
    bool calculate()
    {
        const int g = screen.game; if (!h_.getBool(kLvMusic) || h_.get(kMusic) < -39.5f || !screen.ready(g)) return false;
        return g == kAstro ? loop_.work() : g != kPin && g != kBelt && endless_.work();
    }

    Screen screen;

private:
    static constexpr int kChunk = 128;
    static float limited(float x) { return x > 1.5f ? 1.0f : x < -1.5f ? -1.0f : x - 0.148148f * x * x * x; }
    float rnd() { dice_ = dice_ * 1664525u + 1013904223u; return (float)(dice_ >> 8) / 16777216.0f; }
    static int knobOf(int i) { return i ? kKnob0 : kKnob0 + 12; }                // Q-Link 13 = the top one of the first column, 1 = the bottom one
    float place(int p) const { return 100 * h_.param(p).toNormalised(h_.get(p)); }
    float plain(int p, float place) const { return h_.param(p).toPlain(mpc::clamp(place * 0.01f, 0.0f, 1.0f)); }
    float reach() const { return game_ == kBreak && br_.active(breakout::kFast) ? 1.7f : 1.0f; }      // the orange extra: the paddle goes further for the same movement
    bool twoPlayers() const { return game_ == kDuo && h_.getInt(kLvPlayers) == 1; }
    bool needsPads() const { return game_ == kAstro || game_ == kPin; }
    bool padsKnown() const { return h_.getInt(kLvNote0) > 0 && h_.getInt(kLvNote0 + 2) > 0 && (game_ == kAstro || h_.getInt(kLvNote0 + 1) > 0); }      // Astro Slay needs two pads
    void release() { hold_ = 0; as_.fire = as_.bomb = false; pin_.game.held[0] = pin_.game.held[1] = false; pin_.game.pulling = false; }
    void saveBest() { for (int g = 0; g < kGames; ++g) if (best_[g] > h_.getInt(kLvBest0 + g)) h_.tell(kLvBest0 + g, (float)std::min(best_[g], 9999999)); }

    // --- Beat Belt: Q-Link or pads. Asked once, before the first game; later the two buttons on the page change it
    bool byPads() const { return h_.getInt(kLvControl) == 2; }
    bool beltPadsKnown() const { return h_.getInt(kLvBeltL) > 0 && h_.getInt(kLvBeltR) > 0; }
    void steering()
    {
        if (game_ != kBelt) { control_ = h_.getInt(kLvControl); return; }
        if (choose_ && !h_.getInt(kLvControl) && turned_ > 4) h_.tell(kLvControl, 1);
        const int c = h_.getInt(kLvControl); if (c == control_) return;
        control_ = c; hold_ = 0; const bool go = choose_ || running_ || (learn_ && then_); choose_ = false;
        if (c == 2 && !beltPadsKnown()) { running_ = false; h_.tell(kLvRun, 0); askPads(); then_ = go; }
        else { if (learn_) { learn_ = 0; h_.tell(kLvLearn, 0); } if (c == 1) { h_.tell(kLvLeft, sledPlace()); place_[0] = sledPlace() * 0.01f; } if (go) h_.tell(kLvRun, 1); }
    }
    float sledPlace() const { return 100.0f * (float)belt_.g.sled / (float)(belt::kPlaces - 1); }
    void moveSled(int by) { belt_.g.sled = mpc::clamp(belt_.g.sled + by, 0, belt::kPlaces - 1); h_.tell(kLvLeft, sledPlace()); place_[0] = sledPlace() * 0.01f; }
    void beltPad(int note, bool down)
    {
        const int by = note + 1 == h_.getInt(kLvBeltL) ? -1 : note + 1 == h_.getInt(kLvBeltR) ? 1 : 0;
        if (!down) { if (by && by == hold_) hold_ = 0; return; }
        if (!by) { if (++strange_ >= 3) { strange_ = 0; running_ = false; release(); h_.tell(kLvRun, 0); askPads(); } return; }      // another scale or pad bank: ask again
        strange_ = 0; hold_ = by; holdTime_ = 0.24f; moveSled(by);
    }

    // --- switches: game, start, learn
    void follow()
    {
        const int g = numberOf(h_.getInt(kGame)); if (g < 0) return;
        if (g != game_) { release(); noises_.clear(); game_ = g; screen.game = g; events_ = kFreshGame; running_ = false; over_ = false; learn_ = 0; choose_ = false; h_.tell(kLvRun, 0); h_.tell(kLvLearn, 0); }
        steering();
        const bool learn = h_.getBool(kLvLearn); if (learn && !learn_) { learn_ = 1; then_ = false; running_ = false; choose_ = false; release(); h_.tell(kLvRun, 0); if (game_ == kBelt) { h_.tell(kLvControl, 2); control_ = 2; } } else if (!learn) learn_ = 0;
        bool run = h_.getBool(kLvRun);
        if (run && !running_ && needsPads() && !padsKnown()) { h_.tell(kLvRun, 0); run = false; askPads(); }
        if (run && !running_ && game_ == kBelt && !h_.getInt(kLvControl)) { h_.tell(kLvRun, 0); run = false; if (!choose_) { choose_ = true; turned_ = 0; } }
        if (run && !running_ && game_ == kBelt && byPads() && !beltPadsKnown()) { h_.tell(kLvRun, 0); run = false; askPads(); }
        if (run && !running_ && learn_) { learn_ = 0; h_.tell(kLvLearn, 0); }
        if (run && !running_) start();
        if (!run && running_) release();
        running_ = run;
    }
    void askPads() { learn_ = 1; then_ = true; h_.tell(kLvLearn, 1); }
    void start()
    {
        h_.draws(); dice_ ^= clock_; over_ = false;
        if (game_ == kAstro && as_.state != space::State::Fly) { as_.seed ^= dice_; as_.newGame(); }
        if (game_ == kBreak && (br_.state == breakout::State::Idle || br_.state == breakout::State::Over)) { br_.code = 1 + dice_ % 9998; br_.seed = dice_ | 1; br_.newGame(); events_ |= kFreshGame; }
        if (game_ == kDuo && (du_.state == duel::State::Idle || du_.state == duel::State::Over)) { du_.code = 1 + dice_ % 9998; du_.seed = dice_ | 1; du_.newGame(); events_ |= kFreshGame; }
        if (game_ == kBelt && !belt_.running) { belt_.start(dice_ | 1); belt_.events = 0; events_ |= kFreshGame; }
        if (game_ == kPin && pin_.game.state != pinball::State::Play) { pin_.game.seed = dice_ | 1; pin_.game.newGame(); }
    }
    void stop() { over_ = true; rest_ = 1.0f; running_ = false; release(); h_.tell(kLvRun, 0); saveBest(); }

    // --- pads
    void pad(int note, bool down)
    {
        if (down) h_.draws();
        if (learn_ > 0)
        {
            if (!down) return; for (int i = 1; i < learn_; ++i) if (heard_[i - 1] == note) return;     // different pads
            heard_[learn_ - 1] = note; noises_.tone(440.0f + 110.0f * (float)learn_, 0.12f, 0.3f, Noises::Triangle); const int all = game_ == kAstro || game_ == kBelt ? 2 : 3; if (++learn_ <= all) return;
            if (game_ == kBelt) { h_.tell(kLvBeltL, (float)(heard_[0] + 1)); h_.tell(kLvBeltR, (float)(heard_[1] + 1)); }
            else if (all == 2) { h_.tell(kLvNote0, (float)(heard_[0] + 1)); h_.tell(kLvNote0 + 2, (float)(heard_[1] + 1)); if (h_.getInt(kLvNote0 + 1) == h_.getInt(kLvNote0) || h_.getInt(kLvNote0 + 1) == h_.getInt(kLvNote0 + 2)) h_.tell(kLvNote0 + 1, 0); }
            else for (int i = 0; i < 3; ++i) h_.tell(kLvNote0 + i, (float)(heard_[i] + 1));
            learn_ = 0; strange_ = 0; h_.tell(kLvLearn, 0); if (then_) { h_.tell(kLvRun, 1); follow(); } return;
        }
        if (!needsPads())
        {
            if (game_ == kBelt && choose_) { if (down) { h_.tell(kLvControl, 2); follow(); } return; }
            if (game_ == kBelt && running_) { if (byPads()) beltPad(note, down); return; }
            if (!down) return; if (!running_) { if (rest_ <= 0) { h_.tell(kLvRun, 1); follow(); } return; }
            if (game_ == kDuo) { du_.launch(); return; }
            bool stuck = false; for (const breakout::Ball& b : br_.ball) stuck |= b.on && b.stuck; if (stuck) br_.launch(); else if (br_.shoot()) noises_.tone(1500, 0.1f, 0.12f, Noises::Saw, 200); return;
        }
        if (!padsKnown()) { if (down) askPads(); return; }
        int which = -1; for (int i = 0; i < 3; ++i) if (h_.getInt(kLvNote0 + i) == note + 1) which = i;
        if (which < 0) { if (down && ++strange_ >= 3) { strange_ = 0; running_ = false; release(); h_.tell(kLvRun, 0); askPads(); } return; }      // another scale or pad bank: ask again
        strange_ = 0; if (!running_) { if (down && rest_ <= 0) { h_.tell(kLvRun, 1); follow(); } return; }
        if (game_ == kAstro) (which == 0 ? as_.fire : as_.bomb) = down;
        else if (which == 1) { const int e = pin_.game.action(down); pin_.hear(e); events_ |= e; }
        else { pin_.game.flipper(which == 2, down); if (down && !pin_.game.tilt) pin_.bells.air(0.9f, 0.035f, 0.30f, 0.12f); }
    }
    // The bottom Q-Link moves ship and paddle, the top one the loudness. With two players in Duo: top = left paddle, bottom = right one.
    // They work by their movement; after a moment of rest the Q-Link takes over the place that strip, wheel or finger have reached.
    int turnedBy(int i) const { return i ? (twoPlayers() ? kLvRight : kLvLeft) : twoPlayers() ? kLvLeft : kVolume; }
    void knobs(float sec)
    {
        for (int i = 0; i < 2; ++i)
        {
            const int p = turnedBy(i), q = knobOf(i); const float k = h_.get(q), d = (k - knob_[i]) * (i && game_ == kBelt ? 1.6f : i ? reach() : 1.0f); knob_[i] = k;      // the sled goes from end to end with two thirds of the way
            if (p != turns_[i]) { if (owed_[i]) { owed_[i] = false; h_.notify(turns_[i]); } turns_[i] = p; knobRest_[i] = 1; }
            else if (std::fabs(d) > 1e-4f)
            {
                knobRest_[i] = 0; h_.draws(); if (i && choose_) turned_ += std::fabs(d);
                const float to = plain(p, place(p) + d); if (p == kVolume) h_.tell(p, to); else { h_.set(p, to); owed_[i] = true; } continue;      // the MPC hears of ship and paddle when the knob rests, not at every step
            }
            if (owed_[i] && knobRest_[i] > 0.15f) { owed_[i] = false; h_.notify(p); }
            knobRest_[i] += sec; const float s = place(p); if (knobRest_[i] < 0.4f || std::fabs(s - k) < 0.01f) continue; h_.tell(q, s); knob_[i] = h_.get(q);
        }
    }
    // A finger on the picture moves ship or paddle by its movement. Its control lies over the whole picture, and every change of it makes the
    // MPC paint all of that anew: so it only goes back to the middle if it has come to its end and the paddle is somewhere else
    void fingers(float sec)
    {
        for (int i = 0; i < 2; ++i)
        {
            const float f = h_.get(kLvFingerL + i), d = f - seen_[i]; seen_[i] = f; if (std::fabs(d) > 1e-4f) { still_[i] = 0; h_.draws(); h_.tell(kLvLeft + i, mpc::clamp(h_.get(kLvLeft + i) + d * reach(), 0.0f, 100.0f)); continue; }
            still_[i] += sec; const float s = h_.get(kLvLeft + i); if (still_[i] < 1.0f || std::fabs(s - f) < 1.0f || (f > 8 && f < 92)) continue; still_[i] = 0; h_.tell(kLvFingerL + i, 50); seen_[i] = h_.get(kLvFingerL + i);
        }
    }

    // --- 2 ms of the game
    void step(float dt)
    {
        const int s = mpc::clamp(h_.getInt(kLvSpeed), 0, 2); static const float kBall[3] = { 330, 420, 520 }, kPace[3] = { 0.85f, 1.0f, 1.15f }, kTable[3] = { 0.8f, 1.0f, 1.2f };
        for (int i = 0; i < 2; ++i) place_[i] += (h_.get(kLvLeft + i) * 0.01f - place_[i]) * 0.16f;       // takes the steps out of knob and strip
        if (game_ == kAstro) { as_.steer = place_[0] * 2 - 1; const int e = as_.tick(dt * (s == 1 ? 1 : kPace[s])); hearAstro(e); events_ |= e; best_[kAstro] = std::max(best_[kAstro], as_.points); if (as_.state == space::State::Over) stop(); }
        else if (game_ == kBreak) { br_.pad = 1 - place_[0]; const int e = br_.tick(dt, kBall[s]); hits_ = e & (breakout::kPaddle | breakout::kStuck | breakout::kLost) ? 0 : hits_ + (e & breakout::kBlock ? 1 : 0); hearBlocks(e); events_ |= e; best_[kBreak] = std::max(best_[kBreak], br_.score); if (br_.state == breakout::State::Over) stop(); }
        else if (game_ == kDuo)
        {
            using namespace duel; du_.pad[0] = 1 - place_[0]; if (h_.getInt(kLvPlayers) == 1) du_.pad[1] = 1 - place_[1]; else robot(du_, 1, dt, off_, 1.35f);
            du_.carry(); const int o = du_.tick(dt, kBall[s]); if (o & kPaddleLeft) off_ = (rnd() * 2 - 1) * 1.15f; if (o & 3) hits_ = 0; if (o & kBlock) ++hits_;
            hearBlocks((o & 3 ? 1 : 0) | (o & kWall ? 2 : 0) | (o & kBlock ? 4 : 0) | (o & kHard ? 8 : 0) | (o & kCaught ? 16 : 0) | (o & kMissed ? 32 : 0) | (o & (kNewWall | kWon) ? 64 : 0) | (o & kBoom)); if (o & kZap) noises_.tone(1500, 0.1f, 0.1f, Noises::Saw, 200);
            events_ |= o; if (du_.state == State::Over) stop();
        }
        else if (game_ == kBelt)
        {
            static const float kPads[3] = { 0.75f, 1.0f, 1.3f };
            if (byPads()) { if (hold_ && (holdTime_ -= dt) <= 0) { holdTime_ += 0.09f; moveSled(hold_); } }
            else { const float want = place_[0] * (belt::kPlaces - 1); if (std::fabs(want - (float)belt_.g.sled) > 0.62f) belt_.g.sled = mpc::clamp((int)std::lround(want), 0, belt::kPlaces - 1); }
            belt_.style = h_.getInt(kLvStyle); belt_.play(dt, kPads[s]); belt_.music(dt); events_ |= belt_.events; belt_.events = 0; best_[kBelt] = std::max(best_[kBelt], belt_.g.score); if (!belt_.running) stop();
        }
        else { pin_.music = musicOn_; const int e = pin_.run(dt, kTable[s], [](int, float) {}); events_ |= e; best_[kPin] = std::max(best_[kPin], pin_.game.score); if (pin_.game.state == pinball::State::Over) stop(); }
    }

    // --- sounds. Hits in Astro Slay wait for the next sixteenth of the music
    static float hz(int note) { return 440 * std::pow(2.0f, (float)(note - 69) / 12); }
    void hearAstro(int e)
    {
        if (!e) return; using N = Noises; static const int kRoot[4] = { 45, 41, 48, 43 }, kChord[4] = { 0, 7, 12, 19 }, kFive[5] = { 0, 3, 5, 7, 10 }, kUp[4] = { 0, 4, 7, 12 };
        if (e & 2) noises_.tone(hz(69 + kFive[as_.step * 2 % 5]), 0.06f, 0.035f, N::Square, hz(57), 3500);
        if (e & 8) { noises_.hiss(0.24f, 0.55f, 1500, true); noises_.tone(150, 0.18f, 0.34f, N::Sine, 42); }                // a small enemy: a small explosion, at once
        waiting_ |= e & (16 | 512);
        if ((e & 1) && waiting_)
        {
            const int r = kRoot[(as_.step >> 4) % 4], w = waiting_; waiting_ = 0;
            if (w & 16) { noises_.hiss(0.45f, 0.6f, 1800, true); noises_.tone(120, 0.35f, 0.5f, N::Sine, 38); for (int c : kChord) noises_.tone(hz(r + 24 + c), 0.3f, 0.07f, N::Saw, 0, 6000); }
            if (w & 512) { noises_.hiss(1.6f, 0.8f, 2600, true); noises_.tone(90, 1.2f, 0.7f, N::Sine, 25); }
        }
        if (e & 32) { noises_.hiss(0.4f, 0.6f, 900, true); noises_.tone(300, 0.4f, 0.35f, N::Saw, 60, 6000); }
        if (e & 64) for (int i = 0; i < 4; ++i) noises_.tone(hz(76 + kUp[i]), 0.12f, 0.12f, N::Triangle, 0, 0, 0.055f * (float)i);
        if (e & 4096) noises_.tone(900, 0.4f, 0.12f, N::Sine, 200);
        if (e & 128) { noises_.hiss(0.9f, 0.9f, 2200, true); noises_.tone(100, 0.7f, 0.8f, N::Sine, 28); }
        if (e & 256) for (int i = 0; i < 4; ++i) noises_.tone(i & 1 ? 330.0f : 440.0f, 0.25f, 0.16f, N::Saw, 0, 6000, 0.27f * (float)i);
    }
    // the blocks take their notes from the chord that is playing
    void hearBlocks(int e)
    {
        if (!e) return; using N = Noises; int five[5]; endless_.tones(five); auto fit = [&](int i) { return hz(five[i % 5] + 12 * (i / 5)); };
        if (e & 4) { noises_.tone(fit(std::min(hits_, 14)), 0.2f, 0.24f, N::Triangle); noises_.hiss(0.09f, 0.22f, 3000); }
        if (e & 512) { noises_.hiss(0.7f, 0.9f, 2400, true); noises_.tone(120, 0.5f, 0.8f, N::Sine, 30); }
        if (e & 8) noises_.tone(fit(14), 0.12f, 0.1f, N::Triangle); if (e & 1) noises_.tone(140, 0.14f, 0.5f, N::Sine, 60); if (e & 2) noises_.hiss(0.03f, 0.1f, 6000);
        auto run = [&](std::initializer_list<int> list, float gap, float len, float vol, N::Wave w) { int k = 0; for (int i : list) noises_.tone(fit(i), len, vol, w, 0, 0, gap * (float)k++); };
        if (e & 16) run({ 5, 6, 7, 9 }, 0.055f, 0.12f, 0.12f, N::Triangle); if (e & 32) noises_.tone(400, 0.6f, 0.25f, N::Saw, 60);
        if (e & 64) run({ 0, 1, 2, 4, 5, 6, 7, 9 }, 0.09f, 0.3f, 0.14f, N::Square); if (e & 128) run({ 4, 2, 1, 0 }, 0.2f, 0.35f, 0.2f, N::Saw);
    }
    void sound(float* l, float* r, int n)
    {
        const bool music = musicOn_ && running_;
        if (game_ == kPin) { if (running_ || over_) { if (!running_) pin_.music = 0; pin_.sound(l, r, n, sr_); } }
        else if (game_ == kBelt) { belt_.musicOn = music; for (int i = 0; i < n; ++i) { float a, b; belt_.sample(a, b); l[i] += a; r[i] += b; } }
        else if (game_ != kAstro) { const breakout::State s = br_.state; const bool open = game_ == kDuo ? du_.state == duel::State::Play : s == breakout::State::Play || s == breakout::State::Clear; endless_.add(l, r, n, 0.62f * musicGain_, music, open); }
        loop_.add(l, r, n, 0.50f * musicGain_, music && game_ == kAstro, as_.bossOn, as_.song);
        noises_.add(l, r, n, 0.6f);
    }

    // --- copies for the picture, at most one every 2.5 ms while the game runs
    void post(float sec)
    {
        if (first_) { first_ = false; events_ |= kFreshGame; }
        const bool idle = game_ == kBreak ? br_.state == breakout::State::Idle : game_ == kDuo && du_.state == duel::State::Idle, lively = !running_ && ((over_ && rest_ > 0) || (idle && fresh_ > 0));      // the wall flies in, the last explosion ends
        if (events_ & kFreshGame) fresh_ = 2; else if (fresh_ > 0) fresh_ -= sec;
        since_ += sec; age_ += running_ || lively ? sec : 0; if (since_ < (running_ ? 0.0025f : 0.02f) && !(events_ & kFreshGame)) return;
        Info i; i.running = running_; i.lively = lively; i.over = over_; i.music = musicOn_; i.musicReady = game_ == kBelt ? true : game_ == kAstro ? loop_.ready() : endless_.ready(); i.two = h_.getInt(kLvPlayers) == 1; i.learn = learn_; i.choose = choose_; i.best = best_[game_];
        if (game_ == kAstro) screen.astro.post(as_, i, events_, age_); if (game_ == kBreak) screen.brk.post(br_, i, events_, age_); if (game_ == kDuo) screen.duo.post(du_, i, events_, age_);
        if (game_ == kBelt) screen.belt.post(belt_, i, events_, age_);
        if (game_ == kPin) { i.beat = pin_.beatNow(); for (int k = 0; k < 6; ++k) i.level[k] = pin_.track.level[k]; screen.pin.post(pin_.game, i, events_, age_); }
        events_ = 0; since_ = age_ = 0;
    }

    Host& h_;
    space::Game as_; breakout::Game br_; duel::Game du_; pinball::Play pin_; belt::Play belt_;
    Noises noises_; EndlessPlayer endless_; LoopPlayer loop_; StripTouch touch_;
    int   game_ = -1, learn_ = 0, heard_[3] = {}, strange_ = 0, best_[kGames] = {}, events_ = 0, hits_ = 0, waiting_ = 0, tick_ = 88, until_ = 0;
    bool  running_ = false, over_ = false, then_ = false, musicOn_ = true;
    float sr_ = 44100, rest_ = 0, place_[2] = { 0.5f, 0.5f }, off_ = 0, volume_ = 0, seen_[2] = { 50, 50 }, still_[2] = {}, knob_[2] = { 50, 50 }, knobRest_[2] = {}, since_ = 0, age_ = 0, fresh_ = 0, musicGain_ = 1, bestTime_ = 0;
    int   turns_[2] = { -1, -1 };
    bool  owed_[2] = {}, choose_ = false;
    int   control_ = 0, hold_ = 0;                                // the chosen steering of Beat Belt; the direction of the pad that is held
    float turned_ = 0, holdTime_ = 0;                              // turned_: how far the player has turned the Q-Link while the question is there
    bool  first_ = true;
    uint32_t clock_ = 0, dice_ = 0x2468aceu;
};
