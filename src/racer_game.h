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

constexpr float kTop = 300.0f / 3.6f;                     // top speed
constexpr float kSand = 60.0f / 3.6f;                     // ... beside the road
constexpr float kStage = 2000.0f;                         // metres from checkpoint to checkpoint
constexpr int   kCars = 6;
constexpr float kTouch = 0.33f;                           // cars closer than this side by side touch
constexpr float kEdge = 0.90f, kLimit = 1.0f;            // where the sand begins, how far out you can go

enum class State { Idle, Drive, Over };
enum Event { kCheckpoint = 1, kCrash = 2, kPassed = 4, kTimeUp = 8 };

struct Car { bool on = false; float ahead = 0, x = 0, speed = 0; int colour = 0; float goal = 0, turnAt = 0; };     // goal, turnAt: changes to this lane when it is that near; 0 = never

struct Game
{
    State state = State::Idle;
    float steer = 0.0f;                                   // -1 .. 1, what the player wants
    bool  wheel = false;                                  // false: steer = place on the road, true: like a steering wheel
    float gas = 0.0f, brake = 0.0f;                       // 0 .. 1
    int   traffic = 2;                                    // 0 none, 1 few, 2 normal, 3 heavy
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
        static const Part kRoad[8][13] = {                // 2000 m each, the rest is straight
            { { 260, 0 }, { 180, 0.45f }, { 120, 0 }, { 220, -0.6f }, { 90, 0 }, { 160, 0.8f }, { 150, -0.5f }, { 200, 0 }, { 200, -0.9f }, { 80, 0 }, { 140, 0.65f } },
            { { 160, 0 }, { 260, -0.4f }, { 100, 0.7f }, { 180, 0 }, { 120, -0.8f }, { 120, 0.8f }, { 220, 0 }, { 300, 0.5f }, { 90, 0 }, { 150, -0.75f } },
            { { 420, 0 }, { 200, 0.85f }, { 340, 0 }, { 200, -0.9f }, { 260, 0 }, { 120, 0.6f }, { 120, -0.6f } },
            { { 140, 0 }, { 90, 0.9f }, { 170, 0 }, { 90, -0.9f }, { 170, 0 }, { 90, 0.9f }, { 90, -0.9f }, { 240, 0 }, { 200, 0.5f }, { 120, 0 }, { 110, -1.0f }, { 160, 0 }, { 100, 0.8f } },
            { { 300, 0 }, { 420, 0.35f }, { 200, 0 }, { 420, -0.45f }, { 160, 0 }, { 200, 0.8f } },
            { { 120, 0 }, { 140, -0.7f }, { 140, 0.7f }, { 140, -0.8f }, { 160, 0 }, { 260, 0.6f }, { 100, -0.5f }, { 140, 0 }, { 140, 0.9f }, { 160, -0.9f }, { 160, 0 } },
            { { 180, 0 }, { 220, 0.95f }, { 120, 0 }, { 220, -0.95f }, { 100, 0 }, { 130, 0.8f }, { 130, -0.8f }, { 130, 0.8f }, { 160, 0 }, { 240, -0.7f } },
            { { 140, 0 }, { 120, 0.8f }, { 110, -0.8f }, { 110, 0.9f }, { 200, 0 }, { 300, -0.6f }, { 120, 0.7f }, { 120, 0 }, { 120, -1.0f }, { 120, 1.0f }, { 240, 0 } },
        };
        float d = (float)std::fmod(at, (double)kStage);
        const float hard = stage < 9 ? 0.88f + 0.025f * (float)(stage - 1) : 1.08f;
        for (const Part& p : kRoad[(stage - 1) % 8]) { if (d < p.length) return p.bend * hard; d -= p.length; }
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
        time = 38.0f;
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
    static float bonus(int n) { const float t = 28.0f - 0.5f * (float)(n - 2); return t < 24.5f ? 24.5f : t; }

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
            if (c.ahead < -0.5f || c.ahead > 170.0f) c.on = false;
        }
        // Nobody drives through the car in front, and from the second stage on some of them change the lane
        for (Car& c : car)
        {
            if (!c.on) continue;
            for (const Car& o : car)
                if (o.on && o.ahead > c.ahead && o.ahead - c.ahead < 9.0f && std::fabs(o.x - c.x) < kTouch && c.speed > o.speed) c.speed = o.speed;
            if (c.turnAt <= 0.0f || c.ahead > c.turnAt || c.ahead < 9.0f) continue;
            const float way = clampf(c.goal - c.x, -0.75f * dt, 0.75f * dt);
            bool free = true;
            for (const Car& o : car) if (o.on && &o != &c && std::fabs(o.ahead - c.ahead) < 8.0f && std::fabs(o.x - c.goal) < kTouch) free = false;
            if (free) c.x += way;
        }
        static const int kMost[4] = { 0, 3, 5, 6 };
        const int level = traffic < 0 ? 0 : (traffic > 3 ? 3 : traffic);
        int on = 0;
        float furthest = 0.0f;
        for (const Car& c : car) if (c.on) { ++on; furthest = std::fmax(furthest, c.ahead); }
        const float gap = std::fmax(66.0f - 12.0f * (float)level - 4.0f * (float)(stage - 1), 24.0f);     // metres between two cars
        if (on >= kMost[level] || furthest > 150.0f - gap || speed < 20.0f) return e;
        for (Car& c : car)
        {
            if (c.on) continue;
            int lane = (int)(random() * 3.0f);
            if (lane == lastLane_) lane = (lane + 1) % 3;           // never twice the same lane
            lastLane_ = lane;
            c.on = true;
            c.ahead = 150.0f;
            c.x = c.goal = 0.64f * (float)(lane - 1);
            c.speed = 33.0f + random() * 11.0f;
            c.colour = (lastColour_ = (lastColour_ + 1 + (int)(random() * 3.0f)) % 5);
            c.turnAt = 0.0f;
            if (random() < std::fmin(0.14f * (float)(stage - 1), 0.5f))
            {
                c.turnAt = 60.0f + random() * 25.0f;
                c.goal = lane == 1 ? (random() < 0.5f ? -0.64f : 0.64f) : 0.0f;
            }
            break;
        }
        return e;
    }
    int lastLane_ = 0, lastColour_ = 0;
};

} // namespace racer

#endif // RACER_GAME_H
