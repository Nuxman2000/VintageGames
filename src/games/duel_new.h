// duel_game.h - Break Beat Box Duo: blocks in the middle, a paddle at each side, one ball for both.
//
// The field is 1000 x 520 units (= pixels on the MPC screen), y counts downwards; pipes of 15 units close it
// at the top and bottom, the left and right sides are open. Player 0 is left, player 1 right.
// A block is worth a point for whoever hit the ball last, a missed ball five points for the other one.
// tick() moves everything on by a small time step (about 2 ms) and reports what happened. No plugin or
// display code, no allocation, no I/O: it runs on the audio thread.

#ifndef DUEL_GAME_H
#define DUEL_GAME_H

#include <cmath>
#include <cstdint>
#include "duel_random.h"

namespace duel {

constexpr float kFieldW = 1000.0f, kFieldH = 520.0f, kEdge = 15.0f;
constexpr float kR = 11.0f;                               // radius of a ball
constexpr float kFace[2] = { 58.0f, 942.0f };             // the side of a paddle that hits the ball
constexpr float kPadW = 26.0f, kPadH = 116.0f, kBigH = 186.0f;
constexpr int   kCols = 5, kRows = 10, kCells = kCols * kRows, kWalls = 4;
constexpr float kCellW = 38.0f, kCellH = 49.0f, kCellX = 405.0f;
constexpr float kCapW = 68.0f, kCapH = 34.0f;             // a falling extra
constexpr int   kBalls = 3, kMissPoints = 5;

enum Cell { kEmpty = 0, kSilver = 9, kCracked = 10, kGold = 11, kBomb = 12 };       // 1-8 = a coloured block
enum Extra { kBig = 0, kThree, kSlow, kFive, kLaser, kNumExtras };
enum class State { Idle, Serve, Play, Over };             // Serve: the ball waits on a paddle for a moment
enum Event { kPaddleLeft = 1, kPaddleRight = 2, kWall = 4, kBlock = 8, kHard = 16, kCaught = 32, kMissed = 64, kWon = 128, kNewWall = 256, kBoom = 512, kZap = 1024 };

// r = coloured, S = silver (two hits), G = gold (never breaks). The empty rows are lanes to the other side.
inline const char* wall(int n)
{
    static const char* const kWall[kWalls] = {
        "r.S.r" "rrrrr" "....." "....." "r.G.r" "r.G.r" "....." "....." "rrrrr" "r.S.r",
        ".rrr." "..r.." "....." "....." "rS.Sr" "rS.Sr" "....." "....." "..r.." ".rrr.",
        "r.r.r" ".r.r." "....." "....." ".rSr." ".rSr." "....." "....." ".r.r." "r.r.r",
        "rr.rr" "r...r" "....." "..S.." ".rGr." ".rGr." "..S.." "....." "r...r" "rr.rr",
    };
    return kWall[n % kWalls];
}

struct Ball { bool on = false; float x = 0, y = 0, dx = 1, dy = 0; int last = 0; };         // last: who hit it
struct Capsule { bool on = false; float x = 0, y = 0, way = 1; };

constexpr int kShots = 8;
constexpr float kShotLong = 30.0f, kShotSpeed = 1100.0f, kGun = 15.0f;
struct Shot { bool on[2] = { false, false }; float x = 0, y[2] = { 0, 0 }; int who = 0; };          // x = front of both beams

struct Game
{
    State   state = State::Idle;
    uint8_t cell[kCells] = {};
    float   flash[kCells] = {};                           // seconds a broken block still bursts
    Ball    ball[kBalls];
    Capsule cap[kNumExtras];                              // at most one of each kind is falling
    float   big[2] = { 0, 0 }, slow = 0.0f;               // seconds an extra still works
    float   pad[2] = { 0.5f, 0.5f };                      // 0 = top, 1 = bottom
    int     score[2] = { 0, 0 }, winAt = 50, server = 0, wallNo = 0, breakable = 0;
    int     last = -1;                                    // who hit a ball last, -1 = nobody yet
    bool    extras = true;
    bool    chance = false;                               // walls made by WallMaker
    uint32_t code = 1;                                    // the same code gives the same walls again
    Shot    shot[kShots];
    float   laser[2] = { 0, 0 }, reload[2] = { 0, 0 };    // the laser shoots by itself: the pads belong to both players
    float   wait = 0.0f, rally = 1.0f, quiet = 0.0f;
    float   stale = 0.0f;                                 // seconds since the last block was hit
    int     column = 0;                                   // of the block hit last, for the sound
    int     crossings = 0;                                // how often a ball changed sides (for the test)
    uint32_t seed = 0x13579bu;

    Game() { build(0); serve(0, 0.0f); state = State::Idle; }

    float random() { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8) / 16777216.0f; }
    static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

    float padHeight(int p) const { return big[p] > 0.0f ? kBigH : kPadH; }
    float padCentre(int p) const { const float h = padHeight(p); return kEdge + h * 0.5f + pad[p] * (kFieldH - 2 * kEdge - h); }
    int   ballsOn() const { int n = 0; for (const Ball& b : ball) n += b.on ? 1 : 0; return n; }
    int   winner() const { return score[1] > score[0] ? 1 : 0; }

    void newGame()
    {
        score[0] = score[1] = 0;
        big[0] = big[1] = slow = 0.0f;
        last = -1;
        for (Capsule& c : cap) c.on = false;
        for (Shot& s : shot) s = Shot();
        laser[0] = laser[1] = 0.0f;
        build(0);
        serve(random() < 0.5f ? 0 : 1, 1.2f);
    }

    // A pad was hit: do not wait any longer
    void launch() { if (state == State::Serve) wait = 0.0f; }

    // The waiting ball goes where the paddle goes; call this after moving a paddle
    void carry()
    {
        if (state != State::Serve && state != State::Idle) return;
        ball[0].x = server == 0 ? kFace[0] + kR : kFace[1] - kR;
        ball[0].y = clampf(padCentre(server) - 14.0f, kEdge + kR, kFieldH - kEdge - kR);
    }

    // speed: units per second at the beginning of a rally
    int tick(float dt, float speed)
    {
        for (float& f : flash) if (f > 0.0f) f -= dt;
        if (wait > 0.0f) wait -= dt;
        carry();
        if (state == State::Idle || state == State::Over) return 0;

        for (int p = 0; p < 2; ++p) if (big[p] > 0.0f && big[p] - dt <= 0.0f) setBig(p, 0.0f); else if (big[p] > 0.0f) big[p] -= dt;
        if (slow > 0.0f) slow -= dt;
        int e = 0;
        if (state == State::Play) stale += dt;
        if ((breakable <= 0 || stale > (breakable <= 3 ? 12.0f : 25.0f)) && middleFree()) { build(wallNo + 1); e |= kNewWall; }
        e |= moveCapsules(dt);
        if (state == State::Over) return e;
        e |= moveShots(dt);
        if (state == State::Over) return e;
        if (state == State::Serve)
        {
            if (wait <= 0.0f) { state = State::Play; bounce(ball[0], server); e |= server == 0 ? kPaddleLeft : kPaddleRight; }
            return e;
        }

        quiet += dt;
        const float step = speed * rally * (slow > 0.0f ? 0.6f : 1.0f) * dt;
        for (Ball& b : ball)
        {
            if (!b.on) continue;
            e |= move(b, step);
            if (state == State::Over) return e;
        }
        if (ballsOn() == 0) serve(server, 1.2f);          // whoever missed the last ball serves
        return e;
    }

private:
    void build(int n)
    {
        wallNo = n;
        stale = 0.0f;
        breakable = 0;
        WallMaker maker;
        if (chance && maker.make(code, n + 1, cell))
        {
            for (int i = 0; i < kCells; ++i) { flash[i] = 0.0f; if (cell[i] != kEmpty && cell[i] != kGold) ++breakable; }
            return;
        }
        const char* s = wall(n);
        for (int i = 0; i < kCells; ++i)
        {
            const char c = s[i];
            cell[i] = c == 'r' ? (uint8_t)(1 + (i % kCols * 2 + i / kCols) % 8) : c == 'S' ? kSilver : c == 'G' ? kGold : kEmpty;
            flash[i] = 0.0f;
            if (cell[i] != kEmpty && cell[i] != kGold) ++breakable;
        }
    }

    bool middleFree() const
    {
        for (const Ball& b : ball) if (b.on && b.x > kCellX - 40.0f && b.x < kCellX + kCols * kCellW + 40.0f) return false;
        return true;
    }

    void serve(int p, float seconds)
    {
        for (Ball& b : ball) b = Ball();
        ball[0].on = true;
        ball[0].last = p;
        server = p;
        rally = 1.0f;
        quiet = 0.0f;
        wait = seconds;
        state = State::Serve;
        carry();
    }

    void setBig(int p, float seconds)
    {
        const float c = padCentre(p);
        big[p] = seconds;
        const float h = padHeight(p);
        pad[p] = clampf((c - kEdge - h * 0.5f) / (kFieldH - 2 * kEdge - h), 0.0f, 1.0f);     // the middle stays where it is
    }

    int add(int p, int points)
    {
        score[p] += points;
        if (score[p] < winAt) return 0;
        state = State::Over;
        wait = 1.0f;
        for (Ball& b : ball) b.on = false;
        for (Capsule& c : cap) c.on = false;
        for (Shot& s : shot) s = Shot();
        laser[0] = laser[1] = 0.0f;
        return kWon;
    }

    // Away from the paddle: the further from its middle, the steeper
    void bounce(Ball& b, int p)
    {
        const float off = clampf((b.y - padCentre(p)) / (padHeight(p) * 0.5f + kR), -1.0f, 1.0f);
        const float a = off * 1.0f + (random() - 0.5f) * 0.06f;
        b.dx = p == 0 ? std::cos(a) : -std::cos(a);
        b.dy = std::sin(a);
        if (last >= 0 && last != p) ++crossings;
        b.last = last = p;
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

    int hit(int i, int p)
    {
        column = i % kCols;
        if (cell[i] == kGold) return kHard;
        stale = 0.0f;
        if (cell[i] == kSilver) { cell[i] = kCracked; return kHard | add(p, 1); }
        const bool bomb = cell[i] == kBomb;
        int todo[kCells], n = 0, points = 0;              // a bomb takes its neighbours along, other bombs go off, too
        const auto take = [&](int k) { if (cell[k] == kBomb) todo[n++] = k; cell[k] = kEmpty; flash[k] = 0.12f; --breakable; ++points; };
        take(i);
        while (n > 0)
        {
            const int k = todo[--n], r = k / kCols, c = k % kCols;
            for (int y = r - 1; y <= r + 1; ++y) for (int x = c - 1; x <= c + 1; ++x)
                if (y >= 0 && y < kRows && x >= 0 && x < kCols && cell[y * kCols + x] != kEmpty && cell[y * kCols + x] != kGold) take(y * kCols + x);
        }
        if (extras && random() < 0.2f) drop(i, p);
        return kBlock | (bomb ? kBoom : 0) | add(p, points);
    }

    void drop(int i, int p)
    {
        static const float kChance[kNumExtras] = { 0.26f, 0.24f, 0.16f, 0.16f, 0.18f };
        float r = random();
        int k = 0;
        while (k < kNumExtras - 1 && r >= kChance[k]) r -= kChance[k++];
        if (cap[k].on) return;
        cap[k].on = true;
        cap[k].x = kCellX + ((float)(i % kCols) + 0.5f) * kCellW;
        cap[k].y = kEdge + ((float)(i / kCols) + 0.5f) * kCellH;
        cap[k].way = p == 0 ? -1.0f : 1.0f;
    }

    int move(Ball& b, float step)
    {
        int e = 0;
        const float oldX = b.x;
        b.x += b.dx * step;
        int i = touch(b.x + (b.dx < 0.0f ? -kR : kR), b.y, true);
        if (i >= 0) { b.x = oldX; b.dx = -b.dx; e |= hit(i, b.last); if (state != State::Play) return e; }

        const float oldY = b.y;
        b.y += b.dy * step;
        i = touch(b.x, b.y + (b.dy < 0.0f ? -kR : kR), false);
        if (i >= 0) { b.y = oldY; b.dy = -b.dy; e |= hit(i, b.last); if (state != State::Play) return e; }
        if (b.y < kEdge + kR && b.dy < 0.0f)           { b.y = kEdge + kR;           b.dy = -b.dy; e |= kWall; }
        if (b.y > kFieldH - kEdge - kR && b.dy > 0.0f) { b.y = kFieldH - kEdge - kR; b.dy = -b.dy; e |= kWall; }

        // Too long between gold blocks: turn the ball a little, so that it finds a way out
        if (quiet > 7.0f && e != 0)
        {
            const float a = std::atan2(b.dy, b.dx) + (random() - 0.5f) * 0.8f;
            b.dx = std::cos(a);
            b.dy = std::sin(a);
            quiet = 5.0f;
        }
        if (std::fabs(b.dx) < 0.35f)                      // never straight up and down
        {
            b.dx = b.dx < 0.0f ? -0.35f : 0.35f;
            b.dy = b.dy < 0.0f ? -0.9367f : 0.9367f;
        }

        const int p = b.dx < 0.0f ? 0 : 1;
        const float line = p == 0 ? kFace[0] + kR : kFace[1] - kR;
        const bool passed = p == 0 ? oldX >= line && b.x < line : oldX <= line && b.x > line;
        if (passed && std::fabs(b.y - padCentre(p)) <= padHeight(p) * 0.5f + kR)
        {
            b.x = line;
            bounce(b, p);
            return e | (p == 0 ? kPaddleLeft : kPaddleRight);
        }
        if (b.x < -60.0f || b.x > kFieldW + 60.0f)
        {
            b.on = false;
            server = p;
            e |= kMissed | add(1 - p, kMissPoints);
        }
        return e;
    }

    int moveShots(float dt)
    {
        int e = 0;
        for (int p = 0; p < 2; ++p)
        {
            if (laser[p] <= 0.0f || state != State::Play) continue;
            laser[p] -= dt;
            if ((reload[p] -= dt) > 0.0f) continue;
            for (Shot& s : shot)
            {
                if (s.on[0] || s.on[1]) continue;
                s.on[0] = s.on[1] = true;
                s.who = p;
                s.x = p == 0 ? kFace[0] + 40.0f : kFace[1] - 40.0f;
                s.y[0] = padCentre(p) - padHeight(p) * 0.5f + kGun;
                s.y[1] = padCentre(p) + padHeight(p) * 0.5f - kGun;
                reload[p] = 0.6f;
                e |= kZap;
                break;
            }
        }
        for (Shot& s : shot)
        {
            if (!s.on[0] && !s.on[1]) continue;
            s.x += (s.who == 0 ? kShotSpeed : -kShotSpeed) * dt;
            for (int k = 0; k < 2; ++k)
            {
                if (!s.on[k]) continue;
                const int c = (int)std::floor((s.x - kCellX) / kCellW), r = (int)std::floor((s.y[k] - kEdge) / kCellH);
                if (c >= 0 && c < kCols && r >= 0 && r < kRows && cell[r * kCols + c] != kEmpty)
                {
                    s.on[k] = false;
                    e |= hit(r * kCols + c, s.who);
                    if (state == State::Over) return e;
                }
                else if (s.x < 0.0f || s.x > kFieldW) s.on[k] = false;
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
            c.x += c.way * 170.0f * dt;
            if (c.x < -60.0f || c.x > kFieldW + 60.0f) { c.on = false; continue; }
            const int p = c.way < 0.0f ? 0 : 1;
            const float middle = p == 0 ? kFace[0] - kPadW * 0.5f : kFace[1] + kPadW * 0.5f;
            if (std::fabs(c.x - middle) > (kCapW + kPadW) * 0.5f || std::fabs(c.y - padCentre(p)) > (padHeight(p) + kCapH) * 0.5f) continue;
            c.on = false;
            e |= kCaught;
            if (k == kBig) setBig(p, 20.0f);
            else if (k == kThree) split(p);
            else if (k == kSlow) slow = 12.0f;
            else if (k == kLaser) { laser[p] = 5.0f; reload[p] = 0.0f; }
            else e |= add(p, 5);
            if (state == State::Over) return e;
        }
        return e;
    }

    // Every free place gets a copy of a flying ball, turned a little. All of them fly away from player p, who has caught the extra.
    void split(int p)
    {
        if (state != State::Play) return;
        const Ball* from = nullptr;
        for (const Ball& b : ball) if (b.on && from == nullptr) from = &b;
        if (from == nullptr) return;
        const Ball source = *from;
        const float side = p == 0 ? 1.0f : -1.0f, way = clampf(std::atan2(source.dy, std::fabs(source.dx)), -0.7f, 0.7f);
        float turn = 0.4f;
        for (Ball& b : ball)
        {
            if (&b == from) { b.dx = side * std::cos(way); b.dy = std::sin(way); continue; }
            if (b.on) { b.dx = side * std::fabs(b.dx); continue; }
            b = source;
            const float a = way + turn;
            b.dx = side * std::cos(a);
            b.dy = std::sin(a);
            turn = -turn;
        }
    }
};

} // namespace duel

#endif // DUEL_GAME_H
