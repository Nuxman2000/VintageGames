// road_screen.h - brings the drive of COAST RUN to the screen.
//
//   audio thread    post(): puts a copy of the game down, no locks
//   drawing thread  paint(): takes the newest copy, draws it with road_view.h (492 x 229) and writes it at double size
//                   into the canvas of screendraw.h, then the message (CHECKPOINT! ...) on top
//
// Between two copies the game is moved on by the time that has passed since, so that the road runs evenly.
#pragma once
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "road_text.h"
#include "road_view.h"
#include "screendraw.h"

namespace road {

constexpr int kScreenW = 2 * W, kScreenH = 2 * H;         // must match VIEW in art/racer_skin.py
constexpr int kRound = 16;                                // radius of the round corners, also there
constexpr int kMessageY = 12;

struct State
{
    racer::Game game;
    int  message = 0;                                     // 0 = none, else 1 + number of the text in road_text.h
    bool running = false;
    int64_t at = 0;                                       // when it was put down, microseconds
};

class Screen
{
public:
    // --- audio thread
    void post(const racer::Game& game, int message, bool running)
    {
        State& s = box_[mine_];
        s.game = game; s.message = message; s.running = running; s.at = now();
        mine_ = middle_.exchange(mine_ | kFresh, std::memory_order_acq_rel) & 3;
    }

    // --- any thread
    void showRate(int picturesPerSecond) { rate_ = picturesPerSecond; }
    void begin() { all_ = true; }                         // the next picture has to be drawn, whatever has changed

    // --- drawing thread
    int paint(scr_canvas_t& c)
    {
        if (c.w != kScreenW || c.h != kScreenH) return 0;
        if (middle_.load(std::memory_order_relaxed) & kFresh) theirs_ = middle_.exchange(theirs_, std::memory_order_acq_rel) & 3;
        const int64_t t = now();
        float dt = (float)(t - last_) * 1e-6f;
        last_ = t;
        dt = limit(dt, 0.0f, 0.1f);

        State s = box_[theirs_];
        const bool moving = s.running && s.game.state == racer::State::Drive;
        if (rate_ != shownRate_) { shownRate_ = rate_; rateUntil_ = started_ ? t + 3000000 : 0; }
        const bool rate = t < rateUntil_;
        const Seen seen = { (float)s.game.distance, s.game.x, s.message, (int)s.game.state, rate ? 1 : 0, c.blank };
        const bool same = std::memcmp(&seen, &seen_, sizeof seen) == 0;
        if (!moving && same && !all_.exchange(false)) return 0;
        all_ = false;
        seen_ = seen;
        started_ = true;

        if (moving)
        {
            const float age = limit((float)(t - s.at) * 1e-6f, 0.0f, 0.03f);
            s.game.distance += s.game.speed * age;
            for (racer::Car& o : s.game.car) if (o.on) o.ahead += (o.speed - s.game.speed) * age;
            time_ += dt;
        }
        if (s.game.distance < view_.last - 20.0) { view_.turned = 0; view_.last = s.game.distance; lean_ = 0; wasX_ = s.game.x; }     // a new drive
        // The nose follows the bend and the steering; it swings in softly and back a little faster
        if (moving && dt > 0.0f)
        {
            const float turn = (s.game.x - wasX_) / dt;
            const float want = limit(turn * 0.42f + View::bendAt(s.game.distance + 6) * 0.85f, -1, 1) * limit(s.game.speed / 25, 0, 1);
            lean_ += (want - lean_) * limit(dt * (std::fabs(want) > std::fabs(lean_) ? 7.0f : 9.0f), 0, 1);
        }
        else if (s.game.state != racer::State::Drive) lean_ = 0;
        wasX_ = s.game.x;

        view_.draw(s.game, s.game.x, lean_, time_);
        enlarge(c);
        if (s.message > 0 && s.message <= kTexts) message(c, s.message - 1);
        if (rate) { char line[40]; std::snprintf(line, sizeof line, "ROAD PICTURES %d / S", (int)rate_); write(c, 20, kScreenH - 30, line); }     // the setting was turned
        return 1;
    }

    // The canvas without its round corners: they stay as the skin shows them
    static const scr_shape_t* shape()
    {
        struct Round
        {
            int16_t lo[kScreenW], hi[kScreenW];
            scr_shape_t s{ kScreenW, kScreenH, lo, hi, nullptr };
            Round()
            {
                for (int x = 0; x < kScreenW; ++x)
                {
                    const int in = x < kRound ? x : (x >= kScreenW - kRound ? kScreenW - 1 - x : kRound);
                    const float d = kRound - (in + 0.5f);
                    const int cut = in < kRound ? (int)std::ceil(kRound - std::sqrt((float)(kRound * kRound) - d * d)) : 0;
                    lo[x] = (int16_t)cut;
                    hi[x] = (int16_t)(kScreenH - 1 - cut);
                }
            }
        };
        static const Round round;
        return &round.s;
    }

private:
    static constexpr int kFresh = 4;
    struct Seen { float distance, x; int message, state, second; uint32_t blank; };

    static int64_t now()
    {
        using namespace std::chrono;
        return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
    }

    // Line by line -> column by column, every pixel four times. In blocks, because the columns lie far apart in memory.
    void enlarge(scr_canvas_t& c) const
    {
        constexpr int kBlock = 16;
        for (int from = 0; from < W; from += kBlock)
        {
            const int to = from + kBlock < W ? from + kBlock : W;
            for (int y = 0; y < H; ++y)
            {
                const uint32_t* p = view_.px + y * W + from;
                uint32_t* q = c.px + (size_t)from * 2 * kScreenH + 2 * y;
                for (int x = from; x < to; ++x, q += 2 * kScreenH) { const uint32_t v = *p++; q[0] = v; q[1] = v; }
            }
            for (int x = from; x < to; ++x) std::memcpy(c.px + (size_t)(2 * x + 1) * kScreenH, c.px + (size_t)(2 * x) * kScreenH, kScreenH * sizeof(uint32_t));
        }
    }

    static void message(scr_canvas_t& c, int n)
    {
        const uint8_t* p = (const uint8_t*)kTextPixels + n * kTextW * kTextH;         // column by column
        for (int x = 0; x < kTextW; ++x)
        {
            uint32_t* q = c.px + (size_t)((kScreenW - kTextW) / 2 + x) * kScreenH + kMessageY;
            for (int y = 0; y < kTextH; ++y, ++p, ++q)
            {
                const uint32_t v = kTextPal[*p], a = v >> 24;
                if (a > 250) *q = v & 0xFFFFFF;
                else if (a > 4) *q = mix(*q, v & 0xFFFFFF, (int)a);
            }
        }
    }

    static void write(scr_canvas_t& c, int x0, int y0, const char* text)
    {
        const int len = (int)std::strlen(text) * kLetterW + 16;
        for (int x = x0 - 8; x < x0 - 8 + len && x < kScreenW; ++x)
            for (int y = y0 - 2; y < y0 + kLetterH + 2 && y < kScreenH; ++y) { uint32_t& p = c.px[(size_t)x * kScreenH + y]; p = mix(p, 0x0A0818, 170); }
        for (; *text; ++text, x0 += kLetterW)
        {
            const int ch = *text - 32;
            if (ch < 0 || ch >= kLetters || x0 + kLetterW > kScreenW) continue;
            const uint8_t* p = (const uint8_t*)kLetterPixels + ch * kLetterW * kLetterH;
            for (int x = 0; x < kLetterW; ++x)
                for (int y = 0; y < kLetterH; ++y, ++p) if (*p > 1) { uint32_t& q = c.px[(size_t)(x0 + x) * kScreenH + y0 + y]; q = mix(q, 0xFFFFFF, *p); }
        }
    }

    State box_[3];
    std::atomic<int> middle_{ 1 };                        // the box in between, + kFresh: something new is in it
    int mine_ = 0, theirs_ = 2;                           // audio thread; drawing thread
    std::atomic<int> rate_{ 30 };
    std::atomic<bool> all_{ true };
    // drawing thread only
    View view_{};
    Seen seen_{};
    int64_t last_ = 0, rateUntil_ = 0;
    int shownRate_ = 0;
    bool started_ = false;
    double time_ = 0;
    float lean_ = 0, wasX_ = 0;
};

} // namespace road
