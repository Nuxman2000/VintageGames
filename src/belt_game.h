// belt_game.h - the game BEAT BELT: coloured pads roll down four conveyor belts, one at a time; a sled with three stacks catches them.
//
// The sled has six places: every stack can be brought under every belt, and the sled can also get out of the way. turn() moves each
// stack one place to the right, the right one comes in again at the left. Four of a colour on top of each other, a square of four or an
// X of five (four corners and the middle) disappear. What lies above falls; when that makes the next figure it is a combo: 3, 5, 8 times
// the points. The joker fits to every colour. A figure lets the instrument of its colour play for kLife seconds; all four together:
// double points. Game over: more than kMayMiss pads were missed (every figure gives one back) or more than kHigh pads lie on one stack.
// No sound and no drawing here, no allocation. tick() and turn() return the events since the last call.

#ifndef BELT_GAME_H
#define BELT_GAME_H

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace belt {

constexpr int kLanes = 4, kStacks = 3, kPlaces = 6, kColours = 4, kHigh = 8, kMost = kHigh + 1, kMayMiss = 3;
constexpr int kJoker = 5, kWhite = 6;           // 1-4 = drums, bass, chords, melody; white = is just disappearing
constexpr float kLife = 45.0f, kFallEnd = 0.30f, kFlashTime = 0.35f;
constexpr float kDeep = 150.0f, kThick = 15.0f;            // from the edge of the belts to the sled; one pad on the stack (pixels, as in art/belt_skin.py)
constexpr int kCombo[4] = { 1, 3, 5, 8 };
constexpr int kStarted = 1, kCaught = 2, kSet = 4, kLevelUp = 8, kLost = 16, kFullBand = 32, kMissed = 64;

struct Game
{
    int   colour = 0, lane = 0;                 // the pad that is on its way, 0 = none
    int   next = 0;                             // the colour that comes after it
    float way = 0.0f;                           // 0 = far end of the belt, 1 = front edge
    float fall = -1.0f;                         // seconds since it left the belt, -1 = still on it
    int   pile[kStacks][kMost + 1] = {};        // from the bottom
    bool  dead[kStacks][kMost + 1] = {};
    int   height[kStacks] = {};
    int   sled = 3;                             // 0-5; the left stack is under belt sled - 2
    float life[kColours] = {};                  // seconds that each instrument still plays
    int   score = 0, level = 1, pads = 0, figures = 0, misses = 0;
    int   caught = 0, chain = 0;                // colour of the pad that landed with the last event; figures one after the other
    bool  over = false;

    void start(uint32_t seed)
    {
        *this = Game();
        seed_ = seed | 1u;
        next = pick();
    }

    float travel() const { float t = 1.7f; for (int i = 1; i < level && t > 0.7f; ++i) t *= 0.95f; return std::max(0.7f, t); }       // seconds on the belt
    bool full() const { for (float l : life) if (l <= 0.0f) return false; return true; }
    int laneOf(int stack) const { return sled - 2 + stack; }

    int turn()
    {
        if (over) return 0;
        const int last = kStacks - 1;
        for (int s = last; s > 0; --s)
        {
            std::swap(height[s], height[s - 1]);
            std::swap_ranges(pile[s], pile[s] + kMost + 1, pile[s - 1]);
            std::swap_ranges(dead[s], dead[s] + kMost + 1, dead[s - 1]);
        }
        if (flash_ > 0.0f) return 0;
        chain = 0;
        return figures_();
    }

    int tick(float dt, float speed = 1.0f)
    {
        if (over) return 0;
        int e = caught = 0;
        for (float& l : life) l = std::max(0.0f, l - dt);
        if (flash_ > 0.0f && (flash_ -= dt) <= 0.0f) { sink(); e |= figures_(); }
        if (!colour)
        {
            if (flash_ > 0.0f) return e;            // the next pad waits until everything has fallen
            if (*std::max_element(height, height + kStacks) > kHigh || misses > kMayMiss) { over = true; return e | kLost; }
            fresh();
            return e | kStarted;
        }
        if (fall < 0.0f)
        {
            if ((way += dt * speed / travel()) < 1.0f) return e;
            way = 1.0f;
            fall = 0.0f;
        }
        fall += dt;
        const int s = lane + 2 - sled;
        if (s >= 0 && s < kStacks && fall >= landsAt(s) && height[s] <= kHigh)
        {
            pile[s][height[s]] = caught = colour;
            dead[s][height[s]++] = false;
            score += full() ? 20 : 10;
            e |= kCaught | done();
            if (flash_ <= 0.0f) { chain = 0; e |= figures_(); }
        }
        else if (fall >= kFallEnd) { ++misses; e |= kMissed | done(); }
        return e;
    }

private:
    float    flash_ = 0.0f;
    uint32_t seed_ = 1;

    int random(int n) { seed_ = seed_ * 1664525u + 1013904223u; return (int)((seed_ >> 10) % (uint32_t)n); }

    int done()
    {
        colour = 0;
        fall = -1.0f;
        if (++pads % 10) return 0;
        ++level;
        return kLevelUp;
    }

    // Every tenth pad is a joker; four of ten others have the colour that lies on top of a stack. The fourth colour comes after 40 pads.
    void fresh()
    {
        lane = random(kLanes);
        way = 0.0f;
        colour = next ? next : pick();
        next = pick();
    }

    int pick()
    {
        const int s = random(kStacks);
        if (random(10) == 0) return kJoker;
        if (random(10) < 4 && height[s] > 0 && pile[s][height[s] - 1] != kJoker) return pile[s][height[s] - 1];
        static const int kFirst[4] = { 1, 2, 4, 3 };
        return kFirst[random(pads < 40 ? 3 : 4)];
    }

    float landsAt(int s) const { return kFallEnd * std::sqrt(std::max(0.1f, 1.0f - kThick * (float)height[s] / kDeep)) - 0.01f; }

    // All pads (x, y) of a figure there and of one colour? Then they are marked. Returns the points.
    template <int N> int figure(const int (&at)[N][2], int x, int y, int points, int& won)
    {
        int c = 0;
        for (const auto& p : at)
        {
            if (y + p[1] >= height[x + p[0]]) return 0;
            const int v = pile[x + p[0]][y + p[1]];
            if (v == kJoker) continue;
            if (c && v != c) return 0;
            c = v;
        }
        for (const auto& p : at) dead[x + p[0]][y + p[1]] = true;
        won |= c ? 1 << (c - 1) : 15;               // jokers only: every instrument
        ++figures;
        return points;
    }

    int figures_()
    {
        static const int kColumn[4][2] = { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 0, 3 } }, kSquare[4][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } },
                         kCross[5][2] = { { 0, 0 }, { 2, 0 }, { 1, 1 }, { 0, 2 }, { 2, 2 } };
        int won = 0, points = 0;
        for (int y = 0; y < kMost; ++y)
        {
            for (int s = 0; s < kStacks; ++s) points += figure(kColumn, s, y, 100, won);
            for (int s = 0; s + 1 < kStacks; ++s) points += figure(kSquare, s, y, 100, won);
            points += figure(kCross, 0, y, 250, won);
        }
        if (!points) return 0;
        const bool before = full();
        for (int c = 0; c < kColours; ++c) if (won >> c & 1) life[c] = kLife;
        score += points * level * kCombo[std::min(chain, 3)] * (full() ? 2 : 1);
        ++chain;
        misses = std::max(0, misses - 1);
        flash_ = kFlashTime;
        return kSet | (full() && !before ? kFullBand : 0);
    }

    void sink()
    {
        for (int s = 0; s < kStacks; ++s)
        {
            int to = 0;
            for (int y = 0; y < height[s]; ++y) if (!dead[s][y]) pile[s][to++] = pile[s][y];
            for (int y = to; y <= kMost; ++y) pile[s][y] = 0;
            for (bool& d : dead[s]) d = false;
            height[s] = to;
        }
    }
};

} // namespace belt

#endif // BELT_GAME_H
