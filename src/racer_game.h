// racer_game.h - a drive along the coast against the clock, in the manner of the arcade racers of 1986.
//
// Distances are metres, speeds metres per second. Across the road x counts from -1 (left edge) to
// 1 (right edge). tick() moves everything on by a small time step (about 2 ms) and reports what
// happened. No plugin or display code, no allocation, no I/O: it runs on the audio thread.

#ifndef RACER_GAME_H
#define RACER_GAME_H

#include <cmath>
#include <cstdint>

namespace racer {

// --- the view; must match art/racer_skin.py
constexpr float kFieldW = 1000.0f, kFieldH = 520.0f, kHorizon = 214.0f, kRoadH = kFieldH - kHorizon;
constexpr float kHalf = 430.0f, kBend = 470.0f;           // half width of the road in front, reach of a bend
constexpr float kPeriod = 7.0f;                           // metres from one palm to the next
constexpr float kPerZ = kPeriod / (2.0f / 1.15f);         // metres for one unit of depth
constexpr float kNear = 1.015f;                           // depth of your own car

constexpr float kTop = 300.0f / 3.6f;                     // top speed
constexpr float kSand = 60.0f / 3.6f;                     // ... beside the road
constexpr float kStage = 2000.0f;                         // metres from checkpoint to checkpoint
constexpr int   kCars = 3;
constexpr float kTouch = 0.33f;                           // cars closer than this side by side touch
constexpr float kStartLine = 9.0f;                        // the start banner is this far in front of you
constexpr float kEdge = 0.90f, kLimit = 1.0f;            // where the sand begins, how far out you can go

enum class State { Idle, Drive, Over };
enum Event { kCheckpoint = 1, kCrash = 2, kPassed = 4, kTimeUp = 8 };

struct Car { bool on = false; float ahead = 0, x = 0, speed = 0; int colour = 0; };

struct Game
{
    State state = State::Idle;
    float steer = 0.0f;                                   // -1 .. 1, what the player wants
    bool  wheel = false;                                  // false: steer = place on the road, true: like a steering wheel
    float gas = 0.0f, brake = 0.0f;                       // 0 .. 1
    int   traffic = 2;                                    // cars at the same time
    float x = 0.0f, speed = 0.0f, bend = 0.0f, push = 0.0f;
    double distance = 0.0;                                // since the start
    float time = 0.0f, points = 0.0f, lock = 0.0f;
    int   stage = 1;
    Car   car[kCars];
    uint32_t seed = 0x13579bdu;

    Game() { showroom(); }

    float random()                                        // 0 .. 1
    {
        seed = seed * 1664525u + 1013904223u;
        return (float)(seed >> 8) / 16777216.0f;
    }
    static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
    bool  onSand() const { return std::fabs(x) > kEdge; }

    // The bends of one stage, -1 = sharp left, 1 = sharp right. Later stages use more of them.
    static float roadBend(double at, int stage)
    {
        struct Part { float length, bend; };
        static const Part kRoad[] = {
            { 260, 0 }, { 180, 0.45f }, { 120, 0 }, { 220, -0.6f }, { 90, 0 }, { 160, 0.8f }, { 150, -0.5f },
            { 200, 0 }, { 200, -0.9f }, { 80, 0 }, { 140, 0.65f }, { 200, 0 },
        };                                                // 2000 m together
        float d = (float)std::fmod(at, (double)kStage);
        const float hard = stage < 6 ? 0.80f + 0.04f * (float)(stage - 1) : 1.0f;
        for (const Part& p : kRoad) { if (d < p.length) return p.bend * hard * (stage % 2 == 0 ? -1.0f : 1.0f); d -= p.length; }
        return 0.0f;
    }

    // Before the start: two cars exactly in the outer lanes
    void showroom()
    {
        for (Car& c : car) c = Car();
        car[0].on = car[1].on = true;
        car[0].x = -0.64f; car[0].ahead = 5.0f; car[0].colour = 0;
        car[1].x = 0.64f;  car[1].ahead = 5.0f; car[1].colour = 1;
        x = speed = bend = push = 0.0f;
        distance = 0.0;
        stage = 1;
    }

    void newGame()
    {
        showroom();
        for (Car& c : car) c.on = false;
        time = 42.0f;
        points = 0.0f;
        lock = 0.0f;
        state = State::Drive;
    }

    int tick(float dt)
    {
        if (lock > 0.0f) lock -= dt;
        if (state != State::Drive) return 0;
        int e = 0;

        // Speed: the pedal chooses it, the car needs a while
        const float want = gas * kTop;
        if (speed < want) speed += (3.0f + 0.30f * (want - speed)) * dt;
        else speed -= std::fmin(speed - want, (3.0f + 0.10f * speed) * dt);
        speed -= 45.0f * brake * dt;
        if (onSand() && speed > kSand) speed -= 100.0f * dt;
        speed = clampf(speed, 0.0f, kTop);
        const float v = speed / kTop;

        // Bends push the car outwards, the more the faster
        bend += (roadBend(distance + 25.0, stage) - bend) * clampf(speed * dt / 28.0f, 0.0f, 1.0f);
        const float grip = clampf(speed / 12.0f, 0.0f, 1.0f);      // a standing car cannot move sideways
        float side;
        if (wheel)
        {
            const float s = std::fabs(steer) < 0.05f ? 0.0f : steer;
            push = -bend * v * v * 1.9f;
            side = s * 1.9f * std::sqrt(v) + push;
        }
        else
        {
            const float to = -bend * v * v * 2.1f;            // builds up fast, fades slowly
            push += (to - push) * clampf(dt * (std::fabs(to) > std::fabs(push) ? 3.5f : 1.3f), 0.0f, 1.0f);
            side = clampf((steer * 1.15f + push - x) * 9.0f, -2.6f, 2.6f);
        }
        x = clampf(x + side * grip * dt, -kLimit, kLimit);

        const float step = speed * dt;
        const double before = distance;
        distance += step;
        points = std::fmin(points + step * 5.0f * v, 999999.0f);   // fast metres count more
        if (std::floor(distance / kStage) > std::floor(before / kStage))
        {
            if (stage < 99) ++stage;
            time = std::fmin(time + bonus(stage), 99.0f);
            points = std::fmin(points + 5000.0f, 999999.0f);
            e |= kCheckpoint;
        }

        e |= moveTraffic(dt);

        time -= dt;
        if (time <= 0.0f)
        {
            time = 0.0f;
            state = State::Over;
            lock = 1.0f;
            e |= kTimeUp;
        }
        return e;
    }

    // Seconds for reaching stage n
    static float bonus(int n) { const float t = 30.0f - 0.7f * (float)(n - 2); return t < 23.0f ? 23.0f : t; }

    // --- the picture: t = 0 at the horizon, 1 at the lower edge of the field
    // Metres to the next banner: the start, then the checkpoints
    float toBanner() const
    {
        if (distance < kStartLine) return kStartLine - (float)distance;
        return kStage - (float)std::fmod(distance, (double)kStage);
    }
    static float depth(float ahead) { return 1.0f / (kNear + ahead / kPerZ) - 0.035f; }
    float centre(float t) const { return kFieldW * 0.5f + bend * kBend * std::pow(clampf(1.0f - t, 0.0f, 1.0f), 2.2f); }

private:
    int moveTraffic(float dt)
    {
        int e = 0;
        for (Car& c : car)
        {
            if (!c.on) continue;
            const float before = c.ahead;
            c.ahead += (c.speed - speed) * dt;
            if (c.ahead < 3.2f && before >= 0.0f && std::fabs(c.x - x) < kTouch && speed > c.speed)
            {
                speed = c.speed * 0.5f;                  // bumped into it
                c.ahead = 3.6f;
                c.speed = std::fmin(c.speed + 6.0f, 50.0f);
                e |= kCrash;
            }
            if (before >= 0.0f && c.ahead < 0.0f) { points = std::fmin(points + 500.0f, 999999.0f); e |= kPassed; }
            if (c.ahead < -0.5f || c.ahead > 160.0f) c.on = false;
        }
        int on = 0;
        float furthest = 0.0f;
        for (const Car& c : car) if (c.on) { ++on; furthest = std::fmax(furthest, c.ahead); }
        if (on >= traffic || furthest > 85.0f || speed < 20.0f) return e;
        for (Car& c : car)
        {
            if (c.on) continue;
            int lane = (int)(random() * 3.0f);
            if (lane == lastLane_) lane = (lane + 1) % 3;           // never twice the same lane
            lastLane_ = lane;
            c.on = true;
            c.ahead = 110.0f + random() * 40.0f;
            c.x = 0.64f * (float)(lane - 1);
            c.speed = 33.0f + random() * 11.0f;
            c.colour = (lastColour_ = (lastColour_ + 1) % 3);
            break;
        }
        return e;
    }
    int lastLane_ = 0, lastColour_ = 0;
};

} // namespace racer

#endif // RACER_GAME_H
