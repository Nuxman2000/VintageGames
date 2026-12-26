// pong_game.h - the game itself, without any plugin or display code.
//
// The field is 1000 x 520 units (= pixels on the MPC screen), y counts downwards.
// tick() moves everything on by a small time step (about 2 ms) and reports what
// happened, so that the plugin can make the sounds. No allocation, no I/O:
// it runs on the audio thread.

#ifndef PONG_GAME_H
#define PONG_GAME_H

#include <cmath>
#include <cstdint>

namespace pong {

constexpr float kFieldW = 1000.0f, kFieldH = 520.0f;
constexpr float kBall = 22.0f;                        // side of the ball
constexpr float kPadW = 24.0f, kPadH = 100.0f;        // size of a paddle
constexpr float kPadX = 24.0f;                        // gap between the edge and a paddle
constexpr int   kWinScore = 11;
constexpr float kMaxSpeedUp = 2.4f;                  // the ball gets faster with every hit

enum class State { Idle, Serve, Play, Over };
enum Event { kNone = 0, kHitLeft, kHitRight, kWall, kGoalLeft, kGoalRight, kWon };

struct Game
{
    State state = State::Idle;
    float x = kFieldW * 0.5f, y = kFieldH * 0.5f;     // centre of the ball
    float vx = 0.0f, vy = 0.0f;                       // units per second
    float pad[2] = { 0.5f, 0.5f };                    // 0 = top, 1 = bottom (left, right)
    int   score[2] = { 0, 0 };
    float wait = 0.0f;                                // seconds until the serve
    float speedUp = 1.0f;
    int   serveTo = 1;                                // +1 = to the right, -1 = to the left
    float aimError[2] = { 0.0f, 0.0f };               // the computer does not aim perfectly
    uint32_t seed = 0x1234567u;

    float random()                                    // -1 .. 1
    {
        seed = seed * 1664525u + 1013904223u;
        return (float)(seed >> 8) / 8388608.0f - 1.0f;
    }

    static float padCentre(float p) { return kPadH * 0.5f + p * (kFieldH - kPadH); }

    void newGame()
    {
        score[0] = score[1] = 0;
        serveTo = random() > 0.0f ? 1 : -1;
        serve(1.0f);
    }

    void serve(float seconds)
    {
        state = State::Serve;
        x = kFieldW * 0.5f;
        y = kFieldH * 0.5f;
        vx = vy = 0.0f;
        speedUp = 1.0f;
        wait = seconds;
    }

    // The computer moves paddle `side`; maxSpeed in units per second.
    void computer(int side, float maxSpeed, float error, float dt)
    {
        const bool coming = side == 0 ? vx < 0.0f : vx > 0.0f;
        // The longer the rally (the faster the ball), the worse the aim: every rally ends some day
        const float miss = aimError[side] * error * (0.8f + 0.35f * speedUp);
        const float target = state == State::Play && coming ? y + miss : kFieldH * 0.5f;
        const float now = padCentre(pad[side]);
        const float most = maxSpeed * (coming ? 1.0f : 0.5f) * dt;
        float d = target - now;
        if (std::fabs(d) < 6.0f) return;              // no trembling
        d = d > most ? most : (d < -most ? -most : d);
        const float p = pad[side] + d / (kFieldH - kPadH);
        pad[side] = p < 0.0f ? 0.0f : (p > 1.0f ? 1.0f : p);
    }

    // speed: horizontal speed of the ball right after the serve, units per second.
    Event tick(float dt, float speed)
    {
        if (state == State::Serve)
        {
            wait -= dt;
            if (wait > 0.0f) return kNone;
            state = State::Play;
            vx = (float)serveTo * speed * 0.7f;       // the first ball is a gentle one
            vy = random() * speed * 0.4f;
            aimError[0] = random();
            aimError[1] = random();
            return kNone;
        }
        if (state != State::Play) return kNone;

        const float oldX = x;
        x += vx * dt;
        y += vy * dt;

        Event e = kNone;
        const float r = kBall * 0.5f;
        if (y < r && vy < 0.0f)                { y = 2.0f * r - y;             vy = -vy; e = kWall; }
        if (y > kFieldH - r && vy > 0.0f)      { y = 2.0f * (kFieldH - r) - y; vy = -vy; e = kWall; }

        for (int side = 0; side < 2; ++side)
        {
            // The face of the paddle, moved by half a ball: the line the ball's centre must cross
            const float face = side == 0 ? kPadX + kPadW + r : kFieldW - kPadX - kPadW - r;
            const bool crossed = side == 0 ? (vx < 0.0f && oldX >= face && x < face)
                                           : (vx > 0.0f && oldX <= face && x > face);
            if (!crossed) continue;
            const float off = (y - padCentre(pad[side])) / (kPadH * 0.5f + r);   // -1 .. 1 = hit
            if (off < -1.0f || off > 1.0f) continue;
            speedUp = speedUp * 1.05f > kMaxSpeedUp ? kMaxSpeedUp : speedUp * 1.05f;
            x = face;
            vx = (side == 0 ? 1.0f : -1.0f) * speed * speedUp;
            vy = off * speed * 0.9f + random() * speed * 0.05f;   // the edge of the paddle gives a steep angle
            aimError[1 - side] = random();
            e = side == 0 ? kHitLeft : kHitRight;
        }

        if (x < -r || x > kFieldW + r)
        {
            const int winner = x < 0.0f ? 1 : 0;
            serveTo = winner == 1 ? -1 : 1;                       // serve to the one who missed
            if (++score[winner] >= kWinScore)
            {
                serve(0.0f);
                state = State::Over;
                return kWon;
            }
            serve(1.0f);
            return winner == 0 ? kGoalLeft : kGoalRight;
        }
        return e;
    }
};

} // namespace pong

#endif // PONG_GAME_H
