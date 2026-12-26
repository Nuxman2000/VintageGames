// game_screen.h - brings the five games to the screen (drawing thread)
//
//   audio thread    post(): puts a copy of the game with everything that happened into a queue, no locks. If the queue is full, it is kept for later.
//   worker          make(): loads what the picture of a game needs, once
//   drawing thread  paint(): takes all copies in order (sparks, waves and trails follow them), draws the newest, writes points and messages
#pragma once
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include "font.h"
#include "mpc_resources.h"
#include "screendraw.h"
#undef near                                               // Windows (only for the tests on the PC) has these words for itself
#undef far
#undef small
#include "games/space_view.h"
#include "games/break_view.h"
#include "games/duel_view.h"
#include "games/table_play.h"
#include "games/pin_view.h"
#include "games/belt_view.h"

enum GameNo { kAstro = 0, kBreak, kDuo, kPin, kBelt, kGames };
constexpr int kScreenW = 1000, kScreenH = 524;            // must match CW, CH in art/live_skin.py
constexpr int kFreshGame = (int)0x80000000u;                       // together with the events: a new game has begun

struct Info                                               // what is not in the game itself
{
    bool running = false, lively = false, over = false, music = true, musicReady = false, two = false, choose = false; int learn = 0, best = 0; float beat = 0, level[6] = {};
    int  key() const { return running | over << 1 | music << 2 | musicReady << 3 | two << 4 | learn << 5 | choose << 9; }
};
template <class G> struct Snap { G game; Info info; int events = 0; float dt = 0; };

template <class G> class Queue
{
public:
    // audio thread
    void post(const G& g, const Info& info, int events, float dt)
    {
        kept_ |= events; dt_ = std::fmin(dt_ + dt, 0.1f); const unsigned h = head_.load(std::memory_order_relaxed);
        if (h - tail_.load(std::memory_order_acquire) >= kSize) return;
        Snap<G>& s = box_[h % kSize]; s.game = g; s.info = info; s.events = kept_; s.dt = dt_; kept_ = 0; dt_ = 0; head_.store(h + 1, std::memory_order_release);
    }
    // drawing thread
    template <class F> bool take(F f) { unsigned t = tail_.load(std::memory_order_relaxed); const unsigned h = head_.load(std::memory_order_acquire); if (t == h) return false; for (; t != h; ++t) { now = box_[t % kSize]; f(now); tail_.store(t + 1, std::memory_order_release); } return true; }
    Snap<G> now;
private:
    static constexpr unsigned kSize = 64; Snap<G> box_[kSize]; std::atomic<unsigned> head_{ 0 }, tail_{ 0 }; int kept_ = 0; float dt_ = 0;
};

class Screen
{
public:
    Queue<space::Game> astro; Queue<breakout::Game> brk; Queue<duel::Game> duo; Queue<pinball::Game> pin; Queue<belt::Shown> belt;
    std::atomic<int> game{ 0 };

    // --- worker thread: everything the picture of this game needs. Returns false if something is missing
    void make(int g)
    {
        if (ready_[g] || failed_[g]) return;
        if (g == kAstro) spaceView_ = std::make_unique<space::View>();
        if (g == kBreak) breakView_ = std::make_unique<breakout::View>();
        if (g == kDuo)   duelView_ = std::make_unique<duel::View>();
        if (g == kPin) { auto v = std::make_unique<pinball::View>(); if (!mpc::readFile(mpc::contentPath("Pinball.bin"), pics_) || !v->load(pics_.data(), pics_.size())) { failed_[g] = true; return; } pinView_ = std::move(v); }
        if (g == kBelt) { if (!mpc::readFile(mpc::contentPath("BeatBelt.bin"), beltPics_) || beltPics_.size() != (size_t)belt::kPicPixels * 4) { failed_[g] = true; return; } beltView_ = std::make_unique<belt::View>((const uint32_t*)(const void*)beltPics_.data()); }
        ready_[g] = true;
    }
    bool ready(int g) const { return ready_[g]; }
    void again() { all_ = true; }

    // --- drawing thread
    int paint(scr_canvas_t& c)
    {
        if (c.w != kScreenW || c.h != kScreenH) return 0;
        c_ = &c; const int g = game; const int64_t t = now(); const float dt = std::fmin((float)(t - last_) * 1e-6f, 0.1f); last_ = t; bool fresh = all_.exchange(false) || g != shown_ || c.blank != blank_; shown_ = g; blank_ = c.blank;
        if (!ready_[g])
        {
            if (!fresh && t - drawn_ < 300000) return 0; drawn_ = t; box(0, 0, kScreenW, kScreenH, 0x0B0E18); text(500, 230, failed_[g] ? "THE PICTURES ARE MISSING" : "LOADING ...", kBig, 0x9098C8, 1); return 1;
        }
        if (g == kAstro) return astroPicture(fresh, t);
        if (g == kBreak) return breakPicture(fresh, t);
        if (g == kDuo)   return duoPicture(fresh, t);
        if (g == kBelt)  return beltPicture(fresh, t, dt);
        return pinPicture(fresh, t, dt);
    }

private:
    static int64_t now() { using namespace std::chrono; return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count(); }

    // a stopped game needs few pictures
    bool skip(bool fresh, const Info& i, int64_t t) { const int k = i.key(); if (!fresh && !i.running && !i.lively && k == key_ && t - drawn_ < 200000) return true; key_ = k; drawn_ = t; return false; }

    int astroPicture(bool fresh, int64_t t)
    {
        astro.take([](const Snap<space::Game>&) {}); const Snap<space::Game>& s = astro.now; const space::Game& g = s.game;
        if (skip(fresh, s.info, t)) return 0;
        static const char* const kWorld[3] = { "ISLANDS", "LAVA", "SPACE STATION" };
        spaceView_->draw(g); box(0, 0, kScreenW, 60, 0x0B0E18); box(0, 60, 8, 464, 0x0B0E18); box(992, 60, 8, 464, 0x0B0E18); box(0, 518, kScreenW, 6, 0x0B0E18); twice(spaceView_->px, space::W, space::H, 8, 60);
        char b[64]; std::snprintf(b, sizeof b, "%07d", g.points); text(12, 8, b, kBig, 0xFFFFFF); if (g.chain > 1) { std::snprintf(b, sizeof b, "X%d", g.chain); text(260, 8, b, kBig, 0xFFD75C); }
        std::snprintf(b, sizeof b, "BEST %07d", s.info.best); text(988, 8, b, kBig, 0x6FE9FF, 2); std::snprintf(b, sizeof b, "WORLD %d", g.world + 1); text(560, 8, b, kBig, 0x9098C8, 1);
        if (!s.info.running && !s.info.learn && g.state != space::State::Over) text(500, 96, "ASTRO SLAY", kHuge, 0x7FF0FF, 1, 0x14103C);
        if (g.bossOn && !bossWas_) say("WARNING!", "BOSS AHEAD", 1.8f, t); if (g.bossDead > 0 && deadWas_ <= 0) say("WELL DONE!", "10000 POINTS", 2.2f, t); if (g.world != worldWas_ && g.world > 0) { std::snprintf(b, sizeof b, "WORLD %d", g.world + 1); say(b, kWorld[g.world % 3], 1.8f, t); }
        bossWas_ = g.bossOn; deadWas_ = g.bossDead; worldWas_ = g.world;
        static const char* const kPads[3] = { "SHOT", "BOMB", "" }; messages(s.info, 500, 250, t, kPads, "HIT A PAD OR TOUCH START"); return 1;
    }
    int breakPicture(bool fresh, int64_t t)
    {
        brk.take([this](const Snap<breakout::Game>& s) { if (s.events & kFreshGame) breakView_->fresh(); if (s.dt > 0 || s.events) breakView_->follow(s.game, s.events & ~kFreshGame, s.dt); });
        const Snap<breakout::Game>& s = brk.now; const breakout::Game& g = s.game; if (skip(fresh, s.info, t)) return 0;
        breakView_->draw(g); box(0, 0, kScreenW, 34, 0x0B0E18); box(0, 34, 7, 490, 0x0B0E18); box(992, 34, 8, 490, 0x0B0E18); once(breakView_->px, breakout::VW, breakout::VH, 7, 34);
        char b[64]; std::snprintf(b, sizeof b, "SCORE %d", g.score); text(12, 6, b, kSmall, 0xFFFFFF); std::snprintf(b, sizeof b, "BEST %d", s.info.best); text(230, 6, b, kSmall, 0xFFBE46); std::snprintf(b, sizeof b, "LEVEL %d   CODE %04d", g.levelNo, (int)g.code); text(430, 6, b, kSmall, 0xFF823C);
        for (int i = 0; i < g.lives && i < 6; ++i) { box(690 + i * 20, 6, 12, 22, 0xCDD8EC); box(690 + i * 20, 6, 12, 6, 0xFF463C); box(690 + i * 20, 22, 12, 6, 0xFF463C); }
        const int k = g.shownExtra(); if (k >= 0) box(840, 12, (int)(150 * g.left[k] / g.total[k]), 10, 0xB070FF);
        const char* go = "HIT A PAD OR TOUCH START"; if (s.info.running && g.state == breakout::State::Ready) go = "HIT A PAD"; if (g.state == breakout::State::Clear && s.info.running) say("LEVEL CLEAR!", "WELL DONE", 0.2f, t);
        if (s.info.running && g.state == breakout::State::Ready) { std::snprintf(b, sizeof b, "LEVEL %d", g.levelNo); say(b, go, 0.1f, t); }
        messages(s.info, 480, 270, t, nullptr, go); return 1;
    }
    int duoPicture(bool fresh, int64_t t)
    {
        duo.take([this](const Snap<duel::Game>& s) { if (s.events & kFreshGame) duelView_->fresh(); if (s.dt > 0 || s.events) duelView_->follow(s.game, s.events & ~kFreshGame, s.dt); });
        const Snap<duel::Game>& s = duo.now; const duel::Game& g = s.game; if (skip(fresh, s.info, t)) return 0;
        duelView_->draw(g); box(0, 0, kScreenW, 34, 0x0B0E18); once(duelView_->px, duel::VW, duel::VH, 0, 34);
        char b[64]; std::snprintf(b, sizeof b, "PLAYER 1   %d", g.score[0]); text(12, 6, b, kSmall, 0xFF6A5C); std::snprintf(b, sizeof b, "%d   %s", g.score[1], s.info.two ? "PLAYER 2" : "COMPUTER"); text(988, 6, b, kSmall, 0x6AA8FF, 2); std::snprintf(b, sizeof b, "FIRST TO %d WINS", g.winAt); text(500, 6, b, kSmall, 0x9098C8, 1);
        if (s.info.over) { const bool one = g.score[0] >= g.score[1]; say(one ? "PLAYER 1 WINS!" : s.info.two ? "PLAYER 2 WINS!" : "COMPUTER WINS!", "HIT A PAD TO PLAY AGAIN", 0.4f, t); }
        messages(s.info, 500, 270, t, nullptr, "HIT A PAD OR TOUCH START"); return 1;
    }
    int beltPicture(bool fresh, int64_t t, float dt)
    {
        this->belt.take([this](const Snap<belt::Shown>& s) { if (s.events & kFreshGame) beltView_->fresh(); if (s.dt > 0 || s.events) beltView_->follow(s.game, s.events & ~kFreshGame, s.dt); });
        const Snap<belt::Shown>& s = this->belt.now; if (skip(fresh, s.info, t)) return 0;
        beltView_->best = s.info.best; beltView_->draw(s.game, s.info.running || s.info.lively ? dt : 0); once(beltView_->px, belt::VW, belt::VH, 0, 0);
        static const char* const kPads[3] = { "LEFT", "RIGHT", "" }; messages(s.info, 500, 250, t, kPads, "HIT A PAD OR TOUCH START"); return 1;
    }
    int pinPicture(bool fresh, int64_t t, float dt)
    {
        using namespace pinball; static const char* const kLayer[6] = { "KICK", "HAT", "CLAP", "BASS", "CHORDS", "LEAD" }; static const char* const kGoal[6] = { "", "", "HIT THE BUMPERS", "LEFT RAMP OR TUNNEL", "RAMP OR ORBIT", "SHOOT THE LOCK" }; static const int kNeed[6] = { 1, 1, 6, 1, 2, 1 };
        pin.take([&](const Snap<Game>& s) { const int e = s.events & ~kFreshGame; const Game& g = s.game; if (s.dt > 0 || e) pinView_->follow(g, e, s.dt); char b[40];
            if (e & kJackpot) tell("JACKPOT", "+ 25 000", 2, t); else if (e & kMulti) tell("3 BALLS!", "YOUR TRACK IS READY", 2.5f, t); else if (e & kLayerWon) { std::snprintf(b, sizeof b, "%s!", kLayer[g.layers > 0 && g.layers < 7 ? g.layers - 1 : 0]); tell(b, "PLAYS NOW", 2, t); }
            else if ((e & (kRampDone | kOrbit | kTunnelIn)) && g.combo > 1) { std::snprintf(b, sizeof b, "COMBO X %d", g.combo); tell(b, "", 2, t); } else if ((e & kRampDone) && (e & kTunnelIn)) tell("ON THE RECORD", "+ 5 000", 1.6f, t); else if (e & kRampDone) tell("RAMP", "+ 5 000", 1.6f, t); else if (e & kTunnelIn) tell("TUNNEL", "+ 3 000", 1.6f, t); else if (e & kOrbit) tell("ORBIT", "+ 3 000", 1.6f, t);
            else if (e & kVibeDone) tell("V I B E !", "20 S DOUBLE POINTS", 2.5f, t); else if (e & kSaved) tell("BALL SAVED", "GO ON", 1.6f, t); else if (e & kLost) tell("BALL LOST", "ONE LAYER LESS", 1.6f, t); else if (e & kTilted) tell("TILT", "NO BUMPING", 3, t); });
        const Snap<Game>& s = pin.now; const Game& g = s.game; if (skip(fresh, s.info, t)) return 0;
        pinView_->draw(g, s.info.beat, s.info.running ? dt : 0); box(0, 0, kScreenW, 1, 0x1A0F12); box(0, 523, kScreenW, 1, 0x1A0F12); once(pinView_->px, VW, VH, 0, 1); box(VW, 1, kScreenW - VW, VH, 0x1A0F12);
        char b[64]; const int x = VW + 12, m = VW + 126; text(x, 8, "SCORE", kSmall, 0xF0B850); std::snprintf(b, sizeof b, "%d", g.score); text(988, 26, b, kBig, 0xFFFFFF, 2); text(x, 74, "BEST", kSmall, 0xF0B850); std::snprintf(b, sizeof b, "%d", s.info.best); text(988, 74, b, kSmall, 0xF0BE5C, 2);
        std::snprintf(b, sizeof b, "BALL %d", g.ballNo); text(x, 102, b, kSmall, 0xFFA83C); std::snprintf(b, sizeof b, "BONUS X%d", g.times()); text(988, 102, b, kSmall, 0xFFA83C, 2);
        box(x, 138, 228, 96, 0x2A0C10); if (t < noteUntil_) { text(m, 146, note_, kBig, 0xFF8A30, 1); text(m, 198, under_, kSmall, 0xFFC070, 1); }
        else if (g.multi) { text(m, 146, "JACKPOTS", kBig, 0xFF8A30, 1); text(m, 198, "RAMP ORBIT LOCK TUNNEL", kSmall, 0xFFC070, 1); }
        else if (g.layers < 6) { std::snprintf(b, sizeof b, "NEXT %s", kLayer[g.layers < 0 ? 0 : g.layers]); text(m, 146, b, kBig, 0xFF8A30, 1); const int n = kNeed[g.layers < 0 ? 0 : g.layers]; if (n > 1) std::snprintf(b, sizeof b, "%s  %d / %d", kGoal[g.layers], g.progress, n); else std::snprintf(b, sizeof b, "%s", kGoal[g.layers < 0 ? 0 : g.layers]); text(m, 198, b, kSmall, 0xFFC070, 1); }
        for (int i = 0; i < 6; ++i) { const int y = 252 + i * 34; const bool on = i < g.layers || g.multi; box(x, y + 6, 10, 10, on ? 0xFF5030 : 0x4A2820); text(x + 18, y, kLayer[i], kSmall, on ? 0xFFE0B0 : 0x7A6050); if (on && s.info.running) box(x + 104, y + 6, (int)(124 * std::fmin(1.0f, std::fmax(0.0f, s.info.level[i]))), 12, 0xF0A040); }
        if (pinView_->popup) { std::snprintf(b, sizeof b, "+%d", pinView_->popup); text((int)pinView_->popupX, (int)pinView_->popupY - 24, b, kSmall, 0xFFE880, 1, 0x200818); }
        if (s.info.running && g.waitingBall() >= 0 && g.inPlay() <= 1) { std::snprintf(b, sizeof b, "BALL %d", g.ballNo); say(b, "HOLD THE BALL PAD, LET GO TO SHOOT", 0.1f, t); }
        static const char* const kPads[3] = { "LEFT", "BALL", "RIGHT" }; messages(s.info, 374, 300, t, kPads, "HIT A PAD OR TOUCH START"); return 1;
    }

    // --- messages in the middle: learning the pads, game over, pause; else what the game has to say
    void messages(const Info& i, int x, int y, int64_t t, const char* const* pads, const char* go)
    {
        char b[40];
        if (i.choose) card(x, y, "PADS OR Q-LINK?", "HIT A PAD OR TURN THE BOTTOM Q-LINK");
        else if (i.learn > 0) { static const char* const kThree[3] = { "LEFT", "MIDDLE", "RIGHT" }; std::snprintf(b, sizeof b, "HIT THE PAD FOR %s", pads ? pads[i.learn - 1] : kThree[i.learn - 1]); card(x, y, b, "EVERY TIME A DIFFERENT PAD"); }
        else if (i.running || i.over) { if (t < sayUntil_) card(x, y, say_, sub_); else if (i.over) card(x, y, "GAME OVER", "HIT A PAD TO PLAY AGAIN"); }
        else card(x, y, "READY?", go);
    }
    void say(const char* a, const char* b, float sec, int64_t t) { std::snprintf(say_, sizeof say_, "%s", a); std::snprintf(sub_, sizeof sub_, "%s", b); sayUntil_ = t + (int64_t)(sec * 1e6f); }
    void tell(const char* a, const char* b, float sec, int64_t t) { std::snprintf(note_, sizeof note_, "%s", a); std::snprintf(under_, sizeof under_, "%s", b); noteUntil_ = t + (int64_t)(sec * 1e6f); }
    void card(int x, int y, const char* a, const char* b)
    {
        const int w = std::max(width(a, kBig), width(b, kSmall)) + 56, h = 92; const int x0 = x - w / 2, y0 = y - h / 2;
        for (int i = std::max(0, x0); i < std::min(kScreenW, x0 + w); ++i) for (int j = 0; j < h; ++j) { uint32_t& p = at(i, y0 + j); const bool rim = j < 3 || j >= h - 3 || i < x0 + 3 || i >= x0 + w - 3; p = rim ? 0x7FF0FF : mix(p, 0x0E1030, 225); }
        text(x, y0 + 8, a, kBig, 0x7FF0FF, 1); text(x, y0 + 58, b, kSmall, 0xFFFFFF, 1);
    }

    // --- drawing tools; the canvas lies column by column in memory
    uint32_t& at(int x, int y) { return c_->px[(size_t)x * kScreenH + (size_t)y]; }
    static uint32_t mix(uint32_t a, uint32_t b, int f) { return (((a & 0xFF00FF) * (uint32_t)(256 - f) + (b & 0xFF00FF) * (uint32_t)f) >> 8 & 0xFF00FF) | (((a & 0xFF00) * (uint32_t)(256 - f) + (b & 0xFF00) * (uint32_t)f) >> 8 & 0xFF00); }
    void box(int x, int y, int w, int h, uint32_t col) { for (int i = std::max(0, x); i < std::min(kScreenW, x + w); ++i) for (int j = std::max(0, y); j < std::min(kScreenH, y + h); ++j) at(i, j) = col; }
    static int width(const char* s, const Font& f) { int w = 0; for (; *s; ++s) if (*s >= 32 && *s < 96) w += f.glyph[*s - 32].advance; return w; }
    void text(int x, int y, const char* s, const Font& f, uint32_t col, int place = 0, int shade = -1)       // place: 0 from x on, 1 around x, 2 up to x
    {
        if (shade >= 0) text(x + 2, y + 2, s, f, (uint32_t)shade, place);
        if (place) x -= width(s, f) / (place == 1 ? 2 : 1);
        for (; *s; ++s)
        {
            if (*s < 32 || *s >= 96) continue; const Glyph& g = f.glyph[*s - 32]; const uint8_t* p = f.bits + g.at;
            for (int i = 0; i < g.w; ++i) for (int j = 0; j < f.h; ++j, ++p) if (*p > 2 && (unsigned)(x + i - 1) < (unsigned)kScreenW && (unsigned)(y + j) < (unsigned)kScreenH) { uint32_t& q = at(x + i - 1, y + j); q = mix(q, col, *p + (*p >> 7)); }
            x += g.advance;
        }
    }
    // line by line -> column by column; in blocks, because the columns lie far apart in memory
    void once(const uint32_t* p, int w, int h, int x0, int y0)
    {
        for (int a = 0; a < w; a += 16) { const int b = std::min(w, a + 16); for (int y = 0; y < h; ++y) { const uint32_t* s = p + y * w + a; uint32_t* q = &at(x0 + a, y0 + y); for (int x = a; x < b; ++x, q += kScreenH) *q = *s++ & 0xFFFFFF; } }
    }
    void twice(const uint32_t* p, int w, int h, int x0, int y0)
    {
        for (int a = 0; a < w; a += 16)
        {
            const int b = std::min(w, a + 16); for (int y = 0; y < h; ++y) { const uint32_t* s = p + y * w + a; uint32_t* q = &at(x0 + 2 * a, y0 + 2 * y); for (int x = a; x < b; ++x, q += 2 * kScreenH) q[0] = q[1] = *s++ & 0xFFFFFF; }
            for (int x = a; x < b; ++x) std::memcpy(&at(x0 + 2 * x + 1, y0), &at(x0 + 2 * x, y0), (size_t)(2 * h) * sizeof(uint32_t));
        }
    }

    std::unique_ptr<space::View> spaceView_; std::unique_ptr<breakout::View> breakView_; std::unique_ptr<duel::View> duelView_; std::unique_ptr<pinball::View> pinView_; std::unique_ptr<belt::View> beltView_; std::vector<uint8_t> pics_, beltPics_;
    std::atomic<bool> ready_[kGames] = {}, failed_[kGames] = {}, all_{ true };
    scr_canvas_t* c_ = nullptr; int shown_ = -1, key_ = -1, worldWas_ = 0; uint32_t blank_ = 0; int64_t last_ = 0, drawn_ = 0, sayUntil_ = 0, noteUntil_ = 0; bool bossWas_ = false; float deadWas_ = 0;
    char say_[40] = "", sub_[64] = "", note_[40] = "", under_[40] = "";
};
