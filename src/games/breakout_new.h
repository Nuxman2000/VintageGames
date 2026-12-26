// breakout_game.h - Break Beat Box lying on its side: blocks left, paddle right, extras fall to the right.
//
// The field is 1000 x 520 units (= pixels on the MPC screen), y counts downwards; pipes of 15 units
// close it at the left, top and bottom, the right side is open. tick() moves everything on by a small
// time step (about 2 ms) and reports what happened. No plugin or display code, no allocation, no I/O:
// it runs on the audio thread.

#ifndef BREAKOUT_GAME_H
#define BREAKOUT_GAME_H

#include <cmath>
#include <cstdint>
#include "breakout_random.h"

namespace breakout {

constexpr float kFieldW = 1000.0f, kFieldH = 520.0f, kEdge = 15.0f;
constexpr float kR = 11.0f;                               // radius of a ball
constexpr float kFace = 942.0f, kPadW = 26.0f;            // left side and width of the paddle
constexpr float kPadH = 116.0f, kBigH = 186.0f;
constexpr int   kCols = 8, kRows = 10, kCells = kCols * kRows;
constexpr float kCellW = 38.0f, kCellH = 49.0f, kCellX = 80.0f;
constexpr float kCapW = 68.0f, kCapH = 34.0f;             // a falling extra
constexpr int   kBalls = 3, kMaxLives = 5, kLevels = 8;
constexpr int   kShots = 3;                               // pairs of laser beams in the air at once
constexpr float kShotLong = 30.0f, kShotSpeed = 1100.0f, kGun = 15.0f;    // kGun: from the end of the paddle to its gun

// What a cell holds: 0 = nothing, 1-8 = a coloured block, then:
enum Cell { kEmpty = 0, kSilver = 9, kCracked = 10, kGold = 11, kBomb = 12 };
enum Extra { kBig = 0, kFast, kGlue, kThree, kSlow, kLife, kLaser, kNumExtras };
enum class State { Idle, Ready, Play, Clear, Over };      // Ready: the ball waits on the paddle
enum Event { kPaddle = 1, kWall = 2, kBlock = 4, kHard = 8, kCaught = 16, kLost = 32, kCleared = 64, kOver = 128, kStuck = 256, kBoom = 512 };
// Laser: a pad shoots two beams, each breaks one block (silver: cracks it first, gold: nothing)

// r = the colour of the column, 1-8 = this colour, S = silver (two hits), G = gold (never breaks)
inline const char* level(int n)
{
    static const char* const kLevel[kLevels] = {
        "..rrrrrr" "..rrrrrr" "..rrrrrr" "..rrrrrr" "..rrrrrr" "..rrrrrr" "..rrrrrr" "..rrrrrr" "..rrrrrr" "..rrrrrr",
        "11111111" "22222222" "33333333" "........" "44444444" "55555555" "........" "66666666" "77777777" "88888888",
        "GrrrrrrG" "rrrrrrrr" "rr.SS.rr" "rrrrrrrr" "rrrGGrrr" "rrrGGrrr" "rrrrrrrr" "rr.SS.rr" "rrrrrrrr" "GrrrrrrG",
        "1......." "12......" "123....." "1234...." "12345..." "123456.." "1234567." "12345678" "SSSSSSSS" "........",
        "...88..." "..8888.." ".881188." "88111188" "81133118" "81133118" "88111188" ".881188." "..8888.." "...88...",
        "5.5.5.5." ".6.6.6.6" "5.5.5.5." ".6.6.6.6" "G..SS..G" "G..SS..G" ".3.3.3.3" "4.4.4.4." ".3.3.3.3" "4.4.4.4.",
        "rrrrrr.S" "rrrrrr.S" "rrrrrr.G" "rrrrrr.S" "rrrrrr.S" "rrrrrr.S" "rrrrrr.S" "rrrrrr.G" "rrrrrr.S" "rrrrrr.S",
        "rSrSrSrS" "SrSrSrSr" "rrrrrrrr" "GG.rr.GG" "rrrrrrrr" "rrrrrrrr" "GG.rr.GG" "rrrrrrrr" "rSrSrSrS" "SrSrSrSr",
    };
    return kLevel[(n - 1) % kLevels];
}

struct Ball { bool on = false, stuck = false; float x = 0, y = 0, dx = -1, dy = 0, offset = 0, held = 0; };
struct Capsule { bool on = false; float x = 0, y = 0; };
struct Shot { bool on[2] = { false, false }; float x = 0, y[2] = { 0, 0 }; };     // x = front of both beams

struct Game
{
    State   state = State::Idle;
    uint8_t cell[kCells] = {};
    float   flash[kCells] = {};                           // seconds a broken block still bursts
    Ball    ball[kBalls];
    Capsule cap[kNumExtras];                              // at most one of each kind is falling
    float   left[kNumExtras] = {};                        // seconds an extra still works
    float   total[kNumExtras] = { 20, 20, 15, 1, 15, 1, 10 };
    Shot    shot[kShots];
    int     latest = -1;                                  // the extra caught last
    float   pad = 0.5f;                                   // 0 = top, 1 = bottom
    int     score = 0, lives = 3, levelNo = 1, breakable = 0;
    float   wait = 0.0f;                                  // pause after a lost ball or a cleared level
    float   rally = 1.0f, quiet = 0.0f;
    int     column = 0;                                   // of the block hit last, for the sound
    uint32_t seed = 0x2468aceu;
    bool    chance = false;                               // levels made by LevelMaker
    uint32_t code = 1;                                    // the same code gives the same levels again

    Game() { loadLevel(1); park(); state = State::Idle; }

    float random()                                        // 0 .. 1
    {
        seed = seed * 1664525u + 1013904223u;
        return (float)(seed >> 8) / 16777216.0f;
    }
    static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

    bool  active(int extra) const { return left[extra] > 0.0f; }
    float padHeight() const { return active(kBig) ? kBigH : kPadH; }
    float padCentre() const { const float h = padHeight(); return kEdge + h * 0.5f + pad * (kFieldH - 2 * kEdge - h); }
    int   ballsOn() const { int n = 0; for (const Ball& b : ball) n += b.on ? 1 : 0; return n; }

    // The extra shown at the side: the one caught last, or another one that still works
    int shownExtra() const
    {
        if (latest >= 0 && active(latest)) return latest;
        for (int i = 0; i < kNumExtras; ++i) if (active(i)) return i;
        return -1;
    }

    void loadLevel(int n)
    {
        levelNo = n;
        breakable = 0;
        LevelMaker maker;
        if (chance && maker.make(code, n, cell))
        {
            for (int i = 0; i < kCells; ++i) { flash[i] = 0.0f; if (cell[i] != kEmpty && cell[i] != kGold) ++breakable; }
            return;
        }
        const char* s = level(n);
        for (int i = 0; i < kCells; ++i)
        {
            const char c = s[i];
            uint8_t v = kEmpty;
            if (c == 'r') v = (uint8_t)(1 + i % kCols);
            else if (c >= '1' && c <= '8') v = (uint8_t)(c - '0');
            else if (c == 'S') v = kSilver;
            else if (c == 'G') v = kGold;
            cell[i] = v;
            flash[i] = 0.0f;
            if (v != kEmpty && v != kGold) ++breakable;
        }
    }

    // One ball on the paddle, no extras
    void park()
    {
        setBig(false);
        for (int i = 0; i < kNumExtras; ++i) { cap[i].on = false; left[i] = 0.0f; }
        latest = -1;
        for (Ball& b : ball) b = Ball();
        for (Shot& s : shot) s = Shot();
        ball[0].on = ball[0].stuck = true;
        ball[0].offset = -14.0f;                          // a little above the middle: starts at an angle
        rally = 1.0f;
        quiet = 0.0f;
        state = State::Ready;
        carry();
    }

    void newGame()
    {
        score = 0;
        lives = 3;
        loadLevel(1);
        park();
    }

    // A pad was hit: let go of every ball that sticks to the paddle
    void launch()
    {
        for (Ball& b : ball) if (b.on && b.stuck) { b.stuck = false; bounce(b); }
        if (state == State::Ready) state = State::Play;
    }

    // A pad was hit while the laser works. False: no laser, or all beams are still in the air
    bool shoot()
    {
        if (state != State::Play || !active(kLaser)) return false;
        for (Shot& s : shot)
        {
            if (s.on[0] || s.on[1]) continue;
            s.on[0] = s.on[1] = true;
            s.x = kFace - 40.0f;
            s.y[0] = padCentre() - padHeight() * 0.5f + kGun;
            s.y[1] = padCentre() + padHeight() * 0.5f - kGun;
            return true;
        }
        return false;
    }

    // Balls on the paddle go where it goes; call this after moving the paddle
    void carry()
    {
        const float c = padCentre(), h = padHeight() * 0.5f;
        for (Ball& b : ball)
            if (b.on && b.stuck) { b.x = kFace - kR; b.y = clampf(c + clampf(b.offset, -h, h), kEdge + kR, kFieldH - kEdge - kR); }
    }

    // speed: units per second in level 1
    int tick(float dt, float speed)
    {
        for (float& f : flash) if (f > 0.0f) f -= dt;
        if (wait > 0.0f) wait -= dt;
        carry();
        if (state == State::Clear)
        {
            if (wait <= 0.0f) { loadLevel(levelNo + 1); park(); }
            return 0;
        }
        if (state != State::Play) return 0;

        int e = 0;
        for (int i = 0; i < kNumExtras; ++i)
        {
            if (!active(i)) continue;
            left[i] -= dt;
            if (left[i] > 0.0f) continue;
            left[i] = 0.0f;
            if (i == kBig) { left[i] = 1.0f; setBig(false); }
        }

        const float faster = 1.0f + 0.05f * (float)(levelNo - 1 < 10 ? levelNo - 1 : 10);
        const float step = speed * faster * rally * (active(kSlow) ? 0.6f : 1.0f) * dt;
        quiet += dt;
        for (Ball& b : ball)
        {
            if (!b.on) continue;
            if (b.stuck)
            {
                b.held += dt;
                if (b.held > 6.0f) { b.stuck = false; bounce(b); }      // it does not stick for ever
                continue;
            }
            e |= move(b, step);
            if (state == State::Clear) return e;
        }
        e |= moveShots(dt);
        if (state == State::Clear) return e;
        e |= moveCapsules(dt);

        if (ballsOn() == 0)
        {
            if (--lives <= 0)
            {
                lives = 0;
                for (Capsule& c : cap) c.on = false;
                for (Shot& s : shot) s = Shot();
                state = State::Over;
                wait = 0.6f;
                return e | kOver;
            }
            park();
            wait = 0.4f;
            return e | kLost;
        }
        return e;
    }

private:
    void setBig(bool on)
    {
        const float c = padCentre();
        left[kBig] = on ? total[kBig] : 0.0f;
        const float h = padHeight();
        pad = clampf((c - kEdge - h * 0.5f) / (kFieldH - 2 * kEdge - h), 0.0f, 1.0f);    // the middle stays where it is
    }

    // Away from the paddle: the further from its middle, the steeper
    void bounce(Ball& b)
    {
        const float off = clampf((b.y - padCentre()) / (padHeight() * 0.5f + kR), -1.0f, 1.0f);
        const float a = off * 1.05f + (random() - 0.5f) * 0.06f;
        b.dx = -std::cos(a);
        b.dy = std::sin(a);
        b.held = 0.0f;
        quiet = 0.0f;
        rally = rally * 1.012f > 1.5f ? 1.5f : rally * 1.012f;
    }

    // The solid cell under one side of the ball that is nearest to its middle, or -1
    int touch(float x, float y, bool horizontal) const
    {
        static const float kTry[3] = { 0.0f, -0.7f, 0.7f };
        for (float t : kTry)
        {
            const float px = horizontal ? x : x + t * kR, py = horizontal ? y + t * kR : y;
            const int c = (int)std::floor((px - kCellX) / kCellW), r = (int)std::floor((py - kEdge) / kCellH);
            if (c >= 0 && c < kCols && r >= 0 && r < kRows && cell[r * kCols + c] != kEmpty) return r * kCols + c;
        }
        return -1;
    }

    int hit(int i)
    {
        column = i % kCols;
        if (cell[i] == kGold) return kHard;
        if (cell[i] == kSilver) { cell[i] = kCracked; score += 50; return kHard; }
        const bool bomb = cell[i] == kBomb;
        int todo[kCells], n = 0;                          // a bomb takes its neighbours along, other bombs go off, too
        const auto take = [&](int k) { score += cell[k] == kCracked ? 200 : 50 + 10 * (cell[k] <= 8 ? cell[k] : 8); if (cell[k] == kBomb) todo[n++] = k; cell[k] = kEmpty; flash[k] = 0.12f; --breakable; };
        take(i);
        while (n > 0)
        {
            const int k = todo[--n], r = k / kCols, c = k % kCols;
            for (int y = r - 1; y <= r + 1; ++y) for (int x = c - 1; x <= c + 1; ++x)
                if (y >= 0 && y < kRows && x >= 0 && x < kCols && cell[y * kCols + x] != kEmpty && cell[y * kCols + x] != kGold) take(y * kCols + x);
        }
        if (score > 999999) score = 999999;
        if (breakable <= 0)
        {
            for (Ball& b : ball) b.on = false;
            for (Capsule& c : cap) c.on = false;
            for (Shot& s : shot) s = Shot();
            state = State::Clear;
            wait = 1.6f;
            return kCleared | (bomb ? kBoom : 0);
        }
        if (random() < 0.22f) drop(i);
        return kBlock | (bomb ? kBoom : 0);
    }

    void drop(int i)
    {
        static const float kChance[kNumExtras] = { 0.19f, 0.12f, 0.16f, 0.17f, 0.15f, 0.06f, 0.15f };
        float r = random();
        int k = 0;
        while (k < kNumExtras - 1 && r >= kChance[k]) r -= kChance[k++];
        if (cap[k].on) return;
        cap[k].on = true;
        cap[k].x = kCellX + ((float)(i % kCols) + 0.5f) * kCellW;
        cap[k].y = kEdge + ((float)(i / kCols) + 0.5f) * kCellH;
    }

    int move(Ball& b, float step)
    {
        int e = 0;
        const float oldX = b.x;
        b.x += b.dx * step;
        int i = touch(b.x + (b.dx < 0.0f ? -kR : kR), b.y, true);
        if (i >= 0) { b.x = oldX; b.dx = -b.dx; e |= hit(i); if (state != State::Play) return e; }
        if (b.x < kEdge + kR && b.dx < 0.0f) { b.x = kEdge + kR; b.dx = -b.dx; e |= kWall; }

        const float oldY = b.y;
        b.y += b.dy * step;
        i = touch(b.x, b.y + (b.dy < 0.0f ? -kR : kR), false);
        if (i >= 0) { b.y = oldY; b.dy = -b.dy; e |= hit(i); if (state != State::Play) return e; }
        if (b.y < kEdge + kR && b.dy < 0.0f)           { b.y = kEdge + kR;           b.dy = -b.dy; e |= kWall; }
        if (b.y > kFieldH - kEdge - kR && b.dy > 0.0f) { b.y = kFieldH - kEdge - kR; b.dy = -b.dy; e |= kWall; }

        // Too long between gold and the walls: turn the ball a little, so that it finds a way out
        if (quiet > 8.0f && e != 0)
        {
            const float a = std::atan2(b.dy, b.dx) + (random() - 0.5f) * 0.8f;
            b.dx = std::cos(a);
            b.dy = std::sin(a);
            quiet = 6.0f;
        }
        if (std::fabs(b.dx) < 0.3f)                       // never straight up and down
        {
            b.dx = b.dx < 0.0f ? -0.3f : 0.3f;
            b.dy = b.dy < 0.0f ? -0.954f : 0.954f;
        }

        const float line = kFace - kR;
        if (b.dx > 0.0f && oldX <= line && b.x > line && std::fabs(b.y - padCentre()) <= padHeight() * 0.5f + kR)
        {
            b.x = line;
            e |= kPaddle;
            if (active(kGlue)) { b.stuck = true; b.held = 0.0f; b.offset = b.y - padCentre(); quiet = 0.0f; e |= kStuck; }
            else bounce(b);
        }
        if (b.x > kFieldW + 60.0f) b.on = false;
        return e;
    }

    int moveShots(float dt)
    {
        int e = 0;
        for (Shot& s : shot)
        {
            if (!s.on[0] && !s.on[1]) continue;
            s.x -= kShotSpeed * dt;
            for (int k = 0; k < 2; ++k)
            {
                if (!s.on[k]) continue;
                const int c = (int)std::floor((s.x - kCellX) / kCellW), r = (int)std::floor((s.y[k] - kEdge) / kCellH);
                if (c >= 0 && c < kCols && r >= 0 && r < kRows && cell[r * kCols + c] != kEmpty)
                {
                    s.on[k] = false;
                    e |= hit(r * kCols + c);
                    if (state != State::Play) return e;
                }
                else if (s.x <= kEdge) s.on[k] = false;
            }
        }
        return e;
    }

    int moveCapsules(float dt)
    {
        int e = 0;
        for (int k = 0; k < kNumExtras; ++k)
        {
            Capsule& c = cap[k];
            if (!c.on) continue;
            c.x += 170.0f * dt;
            if (c.x > kFieldW + 90.0f) { c.on = false; continue; }
            const bool there = c.x + kCapW * 0.5f >= kFace && c.x - kCapW * 0.5f <= kFace + kPadW;
            if (!there || std::fabs(c.y - padCentre()) > (padHeight() + kCapH) * 0.5f) continue;
            c.on = false;
            score = score + 100 > 999999 ? 999999 : score + 100;
            latest = k;
            e |= kCaught;
            if (k == kThree) split();
            else if (k == kLife) lives = lives < kMaxLives ? lives + 1 : kMaxLives;
            else if (k == kBig) { if (active(kBig)) left[kBig] = total[kBig]; else setBig(true); }
            else left[k] = total[k];
        }
        return e;
    }

    // Every free place gets a copy of a flying ball, turned a little. All of them fly back into the field: whoever has just caught
    // the extra could not catch three balls that come towards the paddle.
    void split()
    {
        int from = -1;
        for (int i = 0; i < kBalls; ++i) if (ball[i].on && (from < 0 || (ball[from].stuck && !ball[i].stuck))) from = i;
        if (from < 0) return;
        Ball source = ball[from];
        if (source.stuck) { source.dx = -1.0f; source.dy = 0.0f; source.stuck = false; }
        const float way = clampf(std::atan2(source.dy, std::fabs(source.dx)), -0.7f, 0.7f);      // 0 = straight away from the paddle
        float turn = 0.4f;
        for (Ball& b : ball)
        {
            if (&b == &ball[from] && !b.stuck) { b.dx = -std::cos(way); b.dy = std::sin(way); continue; }
            if (b.on) { if (!b.stuck) b.dx = -std::fabs(b.dx); continue; }
            b = source;
            const float a = way + turn;
            b.dx = -std::cos(a);
            b.dy = std::sin(a);
            turn = -turn;
        }
    }
};

} // namespace breakout

#endif // BREAKOUT_GAME_H
