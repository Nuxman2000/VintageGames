// pinball_game.h - the pinball table BEAT MACHINE: physics and rules.
//
// Pixels and seconds, y downwards. tick() moves everything on by a small step (about 2 ms; the fastest ball moves
// less than 3 pixels in that time, so nothing is jumped over) and reports what happened. The plan of the table is in
// pinball_table.h: main field, raised deck with three drum bumpers, and a small room at the left that is reached through a
// tunnel. A ball on a ramp does not collide with anything: it runs along a line, uphill slower, and rolls back if it is
// too slow. A ball that falls down in the small room is not lost, a tube shoots it up again.
// The rules: a track of six layers. Kick and hat play from the start, clap, bass, chords and lead are won one after the
// other, each with its own shots. All six = three balls and jackpots. A lost ball costs one layer. The buttons V I B E
// beside the lock start a party: 20 seconds of double points.
// No plugin or display code, no allocation, no I/O: it runs on the audio thread.

#ifndef PINBALL_GAME_H
#define PINBALL_GAME_H

#include "pinball_table.h"

#include <cmath>
#include <cstdint>

namespace pinball {

constexpr int   kBalls = 3, kRampPoints = kRampStart[kRamps];
constexpr float kPull = 580.0f, kFastest = 1300.0f;             // slope of the table, pixels/s2; pixels/s
constexpr float kSaveTime = 12.0f;
constexpr int   kMultipliers[4] = { 1, 2, 4, 6 };
constexpr int   kMostPoints = 9999990;
constexpr int   kLayers = 6, kFirst = 2, kNeed[kLayers] = { 1, 1, 6, 1, 2, 1 };     // hits that win a layer; the first two are a present
constexpr int   kHelp = 30;                                     // so many bumpers count as one hit of any goal
constexpr float kPartyTime = 20.0f, kUnder = 1.0f;

enum class State { Idle, Play, Over };
enum class Where { Off, Table, Ramp, Hole, Record };
constexpr float kHop = 0.38f, kRide = 1.15f, kSlide = 0.22f, kRideR = 150.0f, kRideFrom = 0.50f, kRideTo = 2.02f, kRecordH = 18.0f;     // seconds; the way on the record
enum Shot { kShotBumper = 1, kShotLane = 2, kShotTarget = 4, kShotRamp = 8, kShotOrbit = 16, kShotLock = 32, kShotTunnel = 64 };
constexpr int   kGoal[kLayers] = { 0, 0, kShotBumper, kShotTunnel, kShotRamp | kShotOrbit, kShotLock };
enum Event { kKick = 1, kClap = 2, kHat = 4, kSlingHit = 8, kTarget = 16, kTargetsDone = 32, kLane = 64, kLanesDone = 128, kOnRamp = 256,
             kRampDone = 512, kOrbit = 1024, kTom = 2048, kLockIn = 4096, kMulti = 8192, kJackpot = 16384, kSaved = 32768, kLost = 65536,
             kTilted = 131072, kOver = 262144, kShoot = 524288, kNudged = 1048576, kTargetsUp = 2097152, kLayerWon = 4194304,
             kLockOut = 8388608, kMagnet = 16777216, kStep = 33554432, kVibe = 1 << 26,
             kVibeDone = 1 << 27, kTunnelIn = 1 << 28, kTubeUp = 1 << 29, kConga = 1 << 30 };

struct Ball
{
    Where where = Where::Off;
    bool  lane = false;                         // still in the plunger lane, or on its way out of it
    float x = 0.0f, y = 0.0f, vx = 0.0f, vy = 0.0f;
    int   ramp = 0;
    float along = 0.0f, speed = 0.0f;           // on a ramp
    float still = 0.0f, restX = 0.0f, restY = 0.0f;     // seconds without real movement, and where
    float hold = 0.0f;                          // in the lock or below the floor
    bool  tunnel = false;                       // on its way through the tunnel, not visible
    bool  drawn = false;                        // the magnet in the mouth of the tunnel has it
};

struct Game
{
    State state = State::Idle;
    Ball  ball[kBalls];
    int   ballNo = 1, ballsPerGame = 3, score = 0, multiplier = 0;          // multiplier: index into kMultipliers
    bool  held[2] = {};                         // flipper pads
    float angle[kNumFlips];                     // all as for a left flipper
    bool  targetUp[4] = { true, true, true, true }, lane[3] = {}, magnet[2] = { true, true }, vibe[4] = {};
    int   layers = kFirst, progress = 0, verse = 0;  // layers that play, hits towards the next one, how often the track was complete
    bool  multi = false, tilt = false, pulling = false;
    float pull = 0.0f, save = 0.0f, wait = 0.0f;
    float party = 0.0f;                         // seconds left
    float chain = 0.0f; int combo = 0;          // seconds left for the next shot of a combo, shots so far
    float height(int ramp, float along) const
    {
        int i = kRampStart[ramp]; const int to = kRampStart[ramp + 1] - 1;
        while (i < to - 1 && along_[i + 1] < along) ++i;
        const float t = (along - along_[i]) / std::fmax(along_[i + 1] - along_[i], 1e-3f);
        return kRampHigh[i] + (kRampHigh[i + 1] - kRampHigh[i]) * (t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t);
    }
    // The left ramp: if the track wants the small room, and else every second time, the ball jumps from its top onto the record,
    // rides on it to the left and falls into the room. b.hold = seconds since the jump
    int  leftShots = 0;
    bool toRecord() const { return !multi && ((wanted() & kShotTunnel) || !(leftShots & 1)); }
    void onRecord(const Ball& b, float& x, float& y, float& h) const
    {
        const float x0 = kRampAt[34][0], y0 = kRampAt[34][1], h0 = kRampHigh[34];
        float t = b.hold;
        if (t < kHop) { t /= kHop; const float x1 = kRecordX + kRideR * std::cos(kRideFrom), y1 = kRecordY + kRideR * std::sin(kRideFrom); x = x0 + (x1 - x0) * t; y = y0 + (y1 - y0) * t; h = h0 + (kRecordH - h0) * t + 90.0f * t * (1.0f - t); return; }
        t = (t - kHop) / kRide;
        const float end = std::fmin(1.0f, std::fmax(0.0f, (b.hold - kHop - kRide) / kSlide)), a = kRideFrom + (kRideTo - kRideFrom) * std::fmin(1.0f, t), r = kRideR + 42.0f * end;
        x = kRecordX + r * std::cos(a); y = kRecordY + r * std::sin(a); h = kRecordH * (1.0f - end * end);
    }
    float bumperHit[kBumpers] = {}, slingHit[3] = {}, vibeHit[4] = {};      // seconds left of the animation
    float roomTime = 0.0f;                      // seconds since a ball came into the small room
    uint32_t seed = 0x13572468u;

    Game()
    {
        for (int f = 0; f < kNumFlips; ++f) angle[f] = kFlips[f].down;
        for (int r = 0; r < kRamps; ++r)
        {
            float d = 0.0f;
            for (int i = kRampStart[r]; i < kRampStart[r + 1]; ++i)
            {
                if (i > kRampStart[r]) d += std::hypot(kRampAt[i][0] - kRampAt[i - 1][0], kRampAt[i][1] - kRampAt[i - 1][1]);
                along_[i] = d;
            }
            length_[r] = d;
        }
    }

    float random() { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8) / 16777216.0f; }
    int   times() const { return kMultipliers[multiplier] * (party > 0.0f ? 2 : 1); }
    int   inPlay() const { int n = 0; for (const Ball& b : ball) n += b.where != Where::Off; return n; }
    bool  waiting(const Ball& b) const { return b.where == Where::Table && b.lane && b.y >= kPlungerY - 0.5f && std::fabs(b.vy) < 5.0f; }
    int   waitingBall() const { for (int i = 0; i < kBalls; ++i) if (waiting(ball[i])) return i; return -1; }
    int   wanted() const { return multi ? kShotRamp | kShotOrbit | kShotLock | kShotTunnel : kGoal[layers < kLayers ? layers : 0]; }
    // -1 = not in an outlane, 0 = left, 1 = right
    static int outlane(const Ball& b)
    {
        if (b.where != Where::Table || b.lane || b.y < 396.0f || b.x < kRoom) return -1;
        return b.x < 278.0f ? 0 : (b.x > 2.0f * kMid - 278.0f && b.x < 704.0f ? 1 : -1);
    }

    void newGame()
    {
        state = State::Play;
        score = multiplier = queue_ = progress = verse = help_ = 0;
        layers = kFirst;
        party = chain = 0.0f;
        combo = 0;
        ballNo = 1;
        for (bool& t : targetUp) t = true;
        for (bool& t : lane) t = false;
        for (bool& t : vibe) t = false;
        for (Ball& b : ball) b = Ball();
        nextBall();
    }

    void flipper(int side, bool down)
    {
        if (down && !held[side] && state == State::Play)           // the lit letters M P C wander with the flippers
        {
            const bool a = lane[0], b = lane[1], c = lane[2];
            if (side == 0) { lane[0] = b; lane[1] = c; lane[2] = a; }
            else           { lane[0] = c; lane[1] = a; lane[2] = b; }
        }
        held[side] = down;
    }

    // The ball pad: pulls the plunger while a ball waits, calls the magnet for a ball in an outlane, else it bumps the table
    int action(bool down)
    {
        if (state != State::Play) return 0;
        if (down && waitingBall() >= 0) { pulling = true; pull = 0.0f; return 0; }
        if (!down && pulling)
        {
            pulling = false;
            const int i = waitingBall();
            if (i < 0) return 0;
            shoot(ball[i], pull);
            return kShoot;
        }
        if (!down || tilt) return 0;
        for (Ball& b : ball)
        {
            const int s = outlane(b);
            if (s < 0 || !magnet[s]) continue;
            magnet[s] = false;
            b.where = Where::Ramp;
            b.ramp = 2 + s;
            b.along = 0.0f;
            while (b.along < 60.0f && at(b.ramp, b.along + 4.0f, 1) > b.y) b.along += 4.0f;       // from where it is
            b.speed = 260.0f;
            return kMagnet;
        }
        nudges_ += 1.0f;
        if (nudges_ > 3.2f) { tilt = true; return kTilted; }
        const float way = random() < 0.5f ? -1.0f : 1.0f;
        for (Ball& b : ball) if (b.where == Where::Table && !b.lane) { b.vx += way * 130.0f; b.vy -= 150.0f; }
        return kNudged;
    }

    int tick(float dt)
    {
        if (state == State::Over && wait > 0.0f) wait -= dt;
        moveParts(dt);
        if (state != State::Play) return 0;
        int e = 0;
        if (nudges_ > 0.0f) nudges_ = std::fmax(0.0f, nudges_ - dt * 0.6f);
        if (chain > 0.0f && (chain -= dt) <= 0.0f) combo = 0;
        if (pulling) pull = std::fmin(1.0f, pull + dt / 0.9f);
        if (save > 0.0f && waitingBall() < 0) save -= dt;
        if (party > 0.0f && (party -= dt) <= 0.0f) { party = 0.0f; for (bool& v : vibe) v = false; }
        if (popUp_ > 0.0f && (popUp_ -= dt) <= 0.0f) { for (bool& t : targetUp) t = true; e |= kTargetsUp; }

        // Balls that the machine brings into play by itself: saved balls and the ones of the multiball
        if (queue_ > 0 && (queueWait_ -= dt) <= 0.0f)
        {
            bool free = true;
            for (const Ball& b : ball) free = free && !(b.where == Where::Table && b.lane);
            for (int i = 0; i < kBalls && free; ++i)
                if (ball[i].where == Where::Off) { place(ball[i]); shoot(ball[i], 0.15f + 0.6f * random()); --queue_; queueWait_ = 0.7f; e |= kShoot; break; }
        }

        for (Ball& b : ball)
        {
            if (b.where == Where::Ramp) e |= tickRamp(b, dt);
            else if (b.where == Where::Table) e |= tickBall(b, dt);
            else if (b.where == Where::Hole && (b.hold -= dt) <= 0.0f)
            {
                b.where = Where::Table;
                if (b.tunnel)                   // out of the tunnel onto the slope: it rolls slowly to the flipper of the small room
                {
                    b.tunnel = false;
                    b.x = kTunnelOutX;
                    b.y = kTunnelOutY;
                    b.vx = 0.0f;
                    b.vy = 90.0f;
                    b.hold = 0.0f;
                    continue;
                }
                out_ = -out_;                   // thrown out to one of the flippers
                b.y = kLockY + 14.0f;
                b.vx = out_ * (150.0f + 50.0f * random());
                b.vy = 60.0f;
                b.hold = 0.4f;                  // does not fall in again at once
                e |= kLockOut;
            }
            else if (b.where == Where::Record)
            {
                const float before = b.hold; b.hold += dt;
                float h; onRecord(b, b.x, b.y, h);
                if (before < kHop && b.hold >= kHop) { points(5000); e |= kRampDone | kTunnelIn | again() | made(kShotRamp | kShotTunnel); }
                if (b.hold >= kHop + kRide + kSlide) { b.where = Where::Table; b.x = kTunnelOutX; b.y = kTunnelOutY; b.vx = 0.0f; b.vy = 90.0f; b.hold = 0.0f; }
            }
            else if (b.where == Where::Off) continue;
        }
        collideBalls();
        for (Ball& b : ball) if (b.where == Where::Table && b.y > kFieldH + 12.0f) e |= drained(b);
        return e;
    }

private:
    float along_[kRampPoints] = {}, length_[kRamps] = {};
    float popUp_ = 0.0f, nudges_ = 0.0f, queueWait_ = 0.0f, turn_[kNumFlips] = {}, out_ = 1.0f;
    int   queue_ = 0, help_ = 0;

    void place(Ball& b) { b = Ball(); b.where = Where::Table; b.lane = true; b.x = kPlungerX; b.y = kPlungerY; }
    void shoot(Ball& b, float power) { b.y = kPlungerY - 1.0f; b.vx = 0.0f; b.vy = -(790.0f + 420.0f * power); }
    void points(int n) { score += n * times(); if (score > kMostPoints) score = kMostPoints; }

    void nextBall()
    {
        for (Ball& b : ball) b = Ball();
        place(ball[0]);
        multi = tilt = pulling = false;
        magnet[0] = magnet[1] = true;
        save = kSaveTime;
        nudges_ = 0.0f;
        multiplier = 0;
        queue_ = 0;
        pull = 0.0f;
    }

    int drained(Ball& b)
    {
        b = Ball();
        if (tilt) { for (Ball& o : ball) if (o.where != Where::Off) return 0; }
        else if (save > 0.0f) { ++queue_; queueWait_ = 0.5f; return kSaved; }
        if (inPlay() + queue_ > 1) return 0;
        if (inPlay() + queue_ == 1)             // the multiball is over: the next verse, the drums stay
        {
            if (multi) { multi = false; layers = 3; progress = 0; ++verse; }
            return 0;
        }
        if (ballNo >= ballsPerGame) { state = State::Over; wait = 1.2f; held[0] = held[1] = false; return kLost | kOver; }
        ++ballNo;
        if (multi) { layers = 3; ++verse; }
        else if (layers > kFirst) --layers;
        progress = 0;
        nextBall();
        return kLost;
    }

    // Ramp, orbit or tunnel within some seconds after another one: a combo
    int again() { combo = chain > 0.0f ? combo + 1 : 1; chain = 7.0f; if (combo > 1) points(2500 * combo); return 0; }

    // A shot was made: does the track want it?
    int made(int shot)
    {
        if (tilt) return 0;
        if (multi)
        {
            if (!(shot & wanted())) return 0;
            points(25000);
            return kJackpot;
        }
        bool counts = (shot & wanted()) != 0;
        if (!counts && shot == kShotBumper && ++help_ >= kHelp) { help_ = 0; counts = true; }
        if (!counts) return 0;
        if (++progress < kNeed[layers]) return kStep;
        progress = help_ = 0;
        ++layers;
        points(5000 * layers);
        if (layers < kLayers) return kLayerWon;
        multi = true;
        save = kSaveTime;
        queue_ += kBalls - inPlay();
        queueWait_ = 0.6f;
        return kLayerWon | kMulti;
    }

    void moveParts(float dt)
    {
        for (int f = 0; f < kNumFlips; ++f)
        {
            const Flip& q = kFlips[f];
            const bool up = held[q.side] && !tilt && state == State::Play;
            const float want = up ? q.up : q.down, before = angle[f];
            if (angle[f] > want) angle[f] = std::fmax(want, angle[f] - q.speed * dt);
            else                 angle[f] = std::fmin(want, angle[f] + 0.6f * q.speed * dt);
            turn_[f] = (angle[f] - before) / dt;
        }
        for (float& t : bumperHit) if (t > 0.0f) t -= dt;
        for (float& t : slingHit)  if (t > 0.0f) t -= dt;
        for (float& t : vibeHit)   if (t > 0.0f) t -= dt;
    }

    // Ball against a rounded bar that itself moves with (wx, wy) at the touching point; returns the speed of the hit, 0 = no contact
    static float bar(Ball& b, float x0, float y0, float x1, float y1, float half, float bounce, float wx = 0.0f, float wy = 0.0f)
    {
        const float dx = x1 - x0, dy = y1 - y0, n = dx * dx + dy * dy;
        float t = n > 0.0f ? ((b.x - x0) * dx + (b.y - y0) * dy) / n : 0.0f;
        t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
        return round(b, x0 + t * dx, y0 + t * dy, half, bounce, wx, wy);
    }
    static float bar(Ball& b, const Segment& s) { return bar(b, s.x0, s.y0, s.x1, s.y1, s.half, s.bounce); }
    static float round(Ball& b, float cx, float cy, float radius, float bounce, float wx = 0.0f, float wy = 0.0f)
    {
        float nx = b.x - cx, ny = b.y - cy;
        const float apart = nx * nx + ny * ny, reach = radius + kR;
        if (apart >= reach * reach) return 0.0f;
        const float d = std::sqrt(apart);
        if (d < 1e-3f) { nx = 0.0f; ny = -1.0f; } else { nx /= d; ny /= d; }
        b.x = cx + nx * reach;
        b.y = cy + ny * reach;
        const float v = (b.vx - wx) * nx + (b.vy - wy) * ny;
        if (v >= 0.0f) return 0.0f;
        const float keep = v > -40.0f ? 0.0f : bounce;          // a rolling ball does not hop
        b.vx -= (1.0f + keep) * v * nx;
        b.vy -= (1.0f + keep) * v * ny;
        return -v;
    }
    // Pushes the ball away from a point with at least this speed
    static void kick(Ball& b, float cx, float cy, float speed)
    {
        const float nx = b.x - cx, ny = b.y - cy, d = std::fmax(std::sqrt(nx * nx + ny * ny), 1e-3f), v = (b.vx * nx + b.vy * ny) / d;
        if (v < speed) { b.vx += (speed - v) * nx / d; b.vy += (speed - v) * ny / d; }
    }

    int tickBall(Ball& b, float dt)
    {
        int e = 0;
        const float oldX = b.x, oldY = b.y;
        if (b.drawn && tilt) b.drawn = false;
        if (b.drawn)                            // straight into the tunnel, past everything else; it turns in a small curve
        {
            const float tx = kTunnelX - b.x, ty = kTunnelY - b.y, d = std::fmax(1.0f, std::sqrt(tx * tx + ty * ty)), fast = std::fmin(700.0f, std::fmax(380.0f, std::sqrt(b.vx * b.vx + b.vy * b.vy))), k = std::fmin(1.0f, 45.0f * dt);
            b.vx += (tx / d * fast - b.vx) * k;
            b.vy += (ty / d * fast - b.vy) * k;
            b.x += b.vx * dt;
            b.y += b.vy * dt;
            return sensors(b, b.x, b.y);
        }
        b.vy += kPull * dt;
        b.x += b.vx * dt;
        b.y += b.vy * dt;
        if (b.hold > 0.0f) b.hold -= dt;
        if (b.lane)
        {
            if (b.x < 690.0f) b.lane = false;
            else if (b.y > kPlungerY && b.x > 704.0f) { b.y = kPlungerY; b.vx = b.vy = 0.0f; }
        }
        else
        {
            e |= sensors(b, oldX, oldY);
            if (b.where != Where::Table) return e;
            bar(b, kGate);
            if (b.y > kTrap.y0 && b.vy < 0.0f) bar(b, kTrap);
            if (b.vy > 0.0f && b.x > 640.0f) bar(b, kBack);
        }
        for (const Segment& s : kWalls)
        {
            if (b.x + 15.0f < std::fmin(s.x0, s.x1) || b.x - 15.0f > std::fmax(s.x0, s.x1)
                || b.y + 15.0f < std::fmin(s.y0, s.y1) || b.y - 15.0f > std::fmax(s.y0, s.y1)) continue;
            bar(b, s);
        }
        // Nothing gets out, whatever happens
        const bool room = b.x < kRoom;
        const float from = room ? 32.0f : 250.0f, to = room ? (b.y > 455.0f ? 230.0f : 187.0f) : 724.0f;
        if (b.x < from) { b.x = from; b.vx = std::fabs(b.vx) * 0.3f; }
        if (b.x > to) { b.x = to; b.vx = -std::fabs(b.vx) * 0.3f; }
        if (b.y < 20.0f) { b.y = 20.0f; b.vy = std::fabs(b.vy) * 0.3f; }
        if (room)                       // squeezed between a target and the ceiling: not through it
        {
            const float rx = b.x - kRecordX, ry = b.y - kRecordY, d = std::sqrt(rx * rx + ry * ry), reach = kRecordR + kR;
            if (d < reach && d > 1.0f) { b.x = kRecordX + rx / d * reach; b.y = kRecordY + ry / d * reach; if (b.vy < 0.0f) b.vy *= -0.4f; }
        }
        if (b.lane) return e;
        if (room) roomTime = b.y < 280.0f && b.x < 52.0f ? 0.0f : roomTime + dt;
        if (room && b.x < 52.0f && b.y < 398.0f && b.vy > 130.0f) b.vy = 130.0f;       // rolls gently down the lane at the left, so that there is time to aim
        for (const auto& p : kPostAt) round(b, p[0], p[1], kPostR, 0.4f);
        const int s = outlane(b);                                           // a magnet that is ready slows the ball down
        if (s >= 0 && magnet[s] && b.vy > 130.0f) b.vy = std::fmax(130.0f, b.vy - 6000.0f * dt);

        static const int kSound[kBumpers] = { kKick, kClap, kHat, kTom, kConga };
        for (int i = 0; i < kBumpers; ++i)
        {
            if (round(b, kBumperAt[i][0], kBumperAt[i][1], kBumperAt[i][2], 0.6f) <= 0.0f || tilt) continue;
            kick(b, kBumperAt[i][0], kBumperAt[i][1], (i < 3 ? 330.0f : roomTime > 8.0f ? 80.0f : 240.0f) + 60.0f * random());
            bumperHit[i] = 0.3f;
            points(500);
            e |= kSound[i] | made(kShotBumper);
        }
        for (int i = 0; i < 2; ++i)
        {
            const Segment& w = kSlings[i];
            const float v = bar(b, w);
            if (v < 50.0f || tilt) continue;
            const float n = std::hypot(w.x1 - w.x0, w.y1 - w.y0), way = i == 0 ? 1.0f : -1.0f;         // straight away from the long side
            const float nx = way * std::fabs(w.y1 - w.y0) / n, ny = -std::fabs(w.x1 - w.x0) / n;
            b.vx += nx * 260.0f;
            b.vy += ny * 260.0f;
            slingHit[i] = 0.18f;
            points(100);
            e |= kSlingHit;
        }
        for (int i = 0; i < 4; ++i)
        {
            if (!targetUp[i]) continue;
            const float x = kTargetAt[i][0], y = kTargetAt[i][1];
            if (bar(b, x - kTargetHalf, y, x + kTargetHalf, y, 5.0f, 0.4f) < 40.0f || tilt) continue;
            targetUp[i] = false;
            points(1000);
            e |= kTarget | made(kShotTarget);
            if (targetUp[0] || targetUp[1] || targetUp[2] || targetUp[3]) continue;
            points(10000);
            popUp_ = 1.2f;
            magnet[0] = magnet[1] = true;                                   // B E A T loads the magnets again
            e |= kTargetsDone;
        }
        if (room && !tilt && bar(b, kKicker) > 40.0f)       // the bumper wall: up and to the left
        {
            const float tired = roomTime > 8.0f ? 0.3f : 1.0f;      // a long visit comes to its end
            b.vx = std::fmin(b.vx, 0.0f) - (120.0f + 60.0f * random()) * tired;
            b.vy = std::fmin(b.vy, 0.0f) - (240.0f + 70.0f * random()) * tired;
            slingHit[2] = 0.18f;
            points(200);
            e |= kSlingHit;
        }
        for (int i = 0; i < 4 && !room && b.vy < 0.0f; ++i)      // V I B E beside the lock; a ball that falls from the deck passes
        {
            const float x = kVibeAt[i][0], y = kVibeAt[i][1];
            if (bar(b, x - kVibeHalf, y, x + kVibeHalf, y, kVibeThick, 0.4f) < 40.0f || tilt) continue;
            vibeHit[i] = 0.15f;
            points(500);
            if (vibe[i]) continue;
            vibe[i] = true;
            points(1500);
            e |= kVibe;
            if (!(vibe[0] && vibe[1] && vibe[2] && vibe[3])) continue;
            points(20000);
            party = kPartyTime;
            e |= kVibeDone;
        }
        flippers(b);
        if (room && b.y > 474.0f) b.vx += 260.0f * dt;          // the floor of the small room rolls the ball to the tube
        if (room && b.x > 205.0f && b.y > 460.0f)
        {
            b.where = Where::Ramp;
            b.ramp = 4;
            b.along = 1.0f;
            b.speed = 760.0f;
            return e | kTubeUp;
        }

        const float v = std::sqrt(b.vx * b.vx + b.vy * b.vy);
        if (v > kFastest) { b.vx *= kFastest / v; b.vy *= kFastest / v; }
        b.vx *= 1.0f - 0.08f * dt;
        b.vy *= 1.0f - 0.08f * dt;
        // Stuck somewhere: a little push. A ball that rests on a raised flipper is the player's business.
        if (std::fabs(b.x - b.restX) + std::fabs(b.y - b.restY) > 6.0f) { b.restX = b.x; b.restY = b.y; b.still = 0.0f; }
        else if ((held[0] || held[1]) && nearFlipper(b)) {}
        else if ((b.still += dt) > 1.2f) { b.still = 0.0f; b.vx += 400.0f * (random() - 0.5f); b.vy -= 260.0f; }
        return e;
    }

    static bool nearFlipper(const Ball& b)
    {
        for (const Flip& q : kFlips) if (std::fabs(b.x - q.x) < q.length + 20.0f && std::fabs(b.y - q.y) < q.length) return true;
        return false;
    }

    void flippers(Ball& b)
    {
        for (int f = 0; f < kNumFlips; ++f)
        {
            const Flip& q = kFlips[f];
            const float way = q.side ? -1.0f : 1.0f, dx = way * std::cos(angle[f]), dy = std::sin(angle[f]);
            float t = (b.x - q.x) * dx + (b.y - q.y) * dy;
            t = t < 0.0f ? 0.0f : (t > q.length ? q.length : t);
            // At rest the thick end gives way: it stands a little higher than the guide in front of it, and a slow ball would stop there
            const float lying = std::fmax(0.0f, 1.0f - (q.down - angle[f]) / 0.2f), soft = f == 4 ? 0.0f : (f < 2 ? 5.6f : 5.0f) * lying * std::fmax(0.0f, 1.0f - t / (0.42f * q.length));
            const float radius = q.thick * (1.0f - 0.4f * t / q.length) - soft, spinning = turn_[f] * way;
            // a point at (rx, ry) from the pivot moves with (-w ry, w rx)
            round(b, q.x + dx * t, q.y + dy * t, radius, turn_[f] < 0.0f ? 0.2f : 0.25f, -spinning * dy * t, spinning * dx * t);
        }
    }

    // Lanes, orbits, lock and the feet of the ramps
    int sensors(Ball& b, float oldX, float oldY)
    {
        if (tilt) return 0;
        int e = 0;
        if (b.x < kRoom) return 0;
        if ((oldY < kLaneY) != (b.y < kLaneY))
            for (int i = 0; i < 3; ++i)
            {
                if (std::fabs(b.x - kLaneX[i]) > 25.0f) continue;
                if (lane[i]) { points(200); e |= made(kShotLane); continue; }
                lane[i] = true;
                points(1000);
                e |= kLane | made(kShotLane);
                if (!(lane[0] && lane[1] && lane[2])) continue;
                for (bool& l : lane) l = false;
                if (multiplier < 3) ++multiplier;
                points(5000);
                e |= kLanesDone;
            }
        if (b.x > 616.0f && b.x < 700.0f)               // up at the right of the deck: over the top into the lanes
        {
            if (oldY >= 160.0f && b.y < 160.0f)
            {
                points(3000);
                b.vx = -230.0f;
                b.vy = std::fmin(b.vy, -520.0f);
                e |= kOrbit | again() | made(kShotOrbit);
            }
            // A curve at the foot throws the ball upwards, so that a flat shot goes round, too
            if (b.y < 320.0f && b.y > 165.0f && b.x > 655.0f && b.vy < 0.0f && b.vy > -680.0f && std::fabs(b.vx) + std::fabs(b.vy) > 330.0f)
            {
                b.vy = -680.0f;
                b.vx *= 0.3f;
            }
        }
        const float tx = b.x - kTunnelX, ty = b.y - kTunnelY;
        // a ball that rolls to the left through the gap between the left ramp and the sling: the magnet takes it
        if (b.vx < -60.0f && b.y > 300.0f && ((b.x >= 298.0f && b.x < 345.0f && b.y < 354.0f) || (b.x > 240.0f && b.x < 298.0f && b.y < 330.0f))) b.drawn = true;
        if (tx * tx + ty * ty < 24.0f * 24.0f)
        {
            b.where = Where::Hole;
            b.tunnel = true;
            b.drawn = false;
            b.vx = b.vy = 0.0f;
            b.hold = kUnder;                    // on its way below the record
            points(3000);
            return e | kTunnelIn | again() | made(kShotTunnel);
        }
        const float hx = b.x - kLockX, hy = b.y - kLockY;
        if (hx * hx + hy * hy < 15.0f * 15.0f && b.vy < 0.0f && b.hold <= 0.0f)
        {
            b.where = Where::Hole;
            b.x = kLockX;
            b.y = kLockY;
            b.vx = b.vy = 0.0f;
            b.hold = 1.0f;
            points(5000);
            return e | kLockIn | made(kShotLock);
        }
        for (int r = 0; r < 2; ++r)             // through the mouth of a ramp
        {
            const float* p = kRampAt[kRampStart[r]];
            const float* q = kRampAt[kRampStart[r] + 1];
            const float n = std::hypot(q[0] - p[0], q[1] - p[1]), ux = (q[0] - p[0]) / n, uy = (q[1] - p[1]) / n;
            const float before = (oldX - p[0]) * ux + (oldY - p[1]) * uy, now = (b.x - p[0]) * ux + (b.y - p[1]) * uy;
            if (before >= 0.0f || now < 0.0f || std::fabs(-(b.x - p[0]) * uy + (b.y - p[1]) * ux) > kWide) continue;
            const float v = b.vx * ux + b.vy * uy;
            if (v < 230.0f) continue;           // too slow: it rolls on below the ramp
            b.where = Where::Ramp;
            b.ramp = r;
            b.along = 1.0f;
            b.speed = std::sqrt(b.vx * b.vx + b.vy * b.vy);
            return e | kOnRamp;
        }
        return e;
    }

    // Place (0 = x, 1 = y) on a ramp
    float at(int ramp, float along, int axis) const
    {
        int i = kRampStart[ramp];
        const int to = kRampStart[ramp + 1] - 1;
        while (i < to - 1 && along_[i + 1] < along) ++i;
        const float n = std::fmax(along_[i + 1] - along_[i], 1e-3f), t = (along - along_[i]) / n;
        return kRampAt[i][axis] + (kRampAt[i + 1][axis] - kRampAt[i][axis]) * t;
    }

    int tickRamp(Ball& b, float dt)
    {
        b.x = at(b.ramp, b.along, 0);
        b.y = at(b.ramp, b.along, 1);
        const float ux = (at(b.ramp, b.along + 1.0f, 0) - b.x), uy = (at(b.ramp, b.along + 1.0f, 1) - b.y);
        if (b.ramp < 2)
        {
            b.speed -= (kPull * 1.1f * (height(b.ramp, b.along + 3.0f) - height(b.ramp, b.along)) / 3.0f + 0.10f * b.speed) * dt;      // the height brakes and pushes
            if (b.along > along_[kRampStart[b.ramp] + kRampTop[b.ramp]] - 25.0f && b.speed < 260.0f) b.speed = 260.0f;     // over the top it always gets to the other end
            if (b.speed > 620.0f) b.speed = std::fmax(620.0f, b.speed - 600.0f * dt);
        }
        b.along += b.speed * dt;
        if (b.ramp == 0 && b.speed > 0.0f && b.along >= along_[34] && b.along < along_[34] + 12.0f)
        {
            if (toRecord()) { ++leftShots; b.where = Where::Record; b.hold = 0.0f; return 0; }
            if (b.along - b.speed * dt < along_[34]) ++leftShots;
        }
        if (b.along > 0.0f && b.along < length_[b.ramp]) return 0;
        const bool done = b.along > 0.0f;
        const int ramp = b.ramp;
        b.where = Where::Table;
        b.vx = ux * (done ? 150.0f : -140.0f);
        b.vy = done ? 60.0f : 120.0f;
        if (ramp == 4) { b.vx = 90.0f + 330.0f * random(); b.vy = 0.0f; }        // into one of the lanes, or past them
        if (!done || ramp >= 2) return 0;
        points(5000);
        return kRampDone | again() | made(kShotRamp);
    }

    void collideBalls()
    {
        for (int i = 0; i < kBalls; ++i)
            for (int j = i + 1; j < kBalls; ++j)
            {
                Ball &a = ball[i], &b = ball[j];
                if (a.where != Where::Table || b.where != Where::Table) continue;
                float nx = b.x - a.x, ny = b.y - a.y;
                const float d = std::sqrt(nx * nx + ny * ny);
                if (d >= 2.0f * kR || d < 1e-3f) continue;
                nx /= d; ny /= d;
                const float push = 0.5f * (2.0f * kR - d), v = (b.vx - a.vx) * nx + (b.vy - a.vy) * ny;
                a.x -= nx * push; a.y -= ny * push; b.x += nx * push; b.y += ny * push;
                if (v >= 0.0f) continue;
                a.vx += 0.9f * v * nx; a.vy += 0.9f * v * ny; b.vx -= 0.9f * v * nx; b.vy -= 0.9f * v * ny;
            }
    }
};

} // namespace pinball

#endif // PINBALL_GAME_H
