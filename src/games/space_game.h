// space_game.h - a flight over three rolling worlds, in time with the beat. Draft.
//
// Places: x = left/right, d = distance ahead of the camera along the ground, h = height; one unit is about a metre and a half.
// The world comes towards the camera, your ship stays at d = kMe. Everything that attacks flies at height kHigh.
// tick() moves on by a small step and reports events. No drawing, no allocation: it can run on the audio thread.
#pragma once
#include <cmath>
#include <cstdint>

namespace space {

constexpr float kMe = 8.5f, kHigh = 2.5f, kLane = 11.0f, kFar = 54.0f, kScroll = 10.0f;
constexpr float kSixteenth = 60.0f / 138.0f / 4.0f;
constexpr int   kFoes = 48, kShots = 64, kBullets = 80, kBlasts = 40, kBlocks = 40, kPods = 4;
constexpr int   kWaves = 24, kShield = 5, kBombs = 5;

enum Kind { Dart, Disc, Mine, Tank, Gun, Boss };
enum Event { kStep = 1, kShoot = 2, kHit = 4, kKill = 8, kBigKill = 16, kHurt = 32, kPodE = 64, kBombE = 128, kBossIn = 256, kBossDead = 512, kOver = 1024, kNewWorld = 2048, kBombDrop = 4096 };
enum class State { Idle, Fly, Over };

struct Foe    { bool on; int kind, hp, most, path, group; float x, d, h, age, from, phase, flash, bank; };
struct Shot   { bool on; float x, d, vx; };
struct Bullet { bool on; float x, d, h, vx, vd; int look; };
struct Blast  { bool on; float x, d, h, age, size; };
struct Block  { bool on; float x, d, w, l, tall, top; uint32_t seed; float full, lift; bool pillar; };    // top: how wide the roof is against the foot
struct Pod    { bool on; float x, d; int what; };

struct Game
{
    // what the player does
    float steer = 0;                                      // -1 .. 1: the place
    bool  fire = false, bomb = false;

    State state = State::Idle;
    float x = 0, bank = 0, safe = 0, shake = 0, change = 0;
    int   shield = kShield, power = 1, bombs = 2, world = 0, points = 0, chain = 1, wave = 0, step = 0, kills = 0, walls = 0;                    // walls: how often you hit a pillar
    double way = 0, time = 0, song = 0;      // song: seconds of music since the start of the game
    float beat = 0, chainLeft = 0, bossDead = 0, bombAt = 0, bombX = 0, ring = 0, ringX = 0, ringD = 0;
    bool  bossOn = false, bombWas = false;
    Foe foe[kFoes]{}; Shot shot[kShots]{}; Bullet bullet[kBullets]{}; Blast blast[kBlasts]{}; Block block[kBlocks]{}; Pod pod[kPods]{};
    uint32_t seed = 12345;

    float random() { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8) / 16777216.0f; }
    static float limit(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
    template <class T, int N> static T* free(T (&list)[N]) { for (T& t : list) if (!t.on) { t = T{}; t.on = true; return &t; } return nullptr; }
    template <class T, int N> static void clear(T (&list)[N]) { for (T& t : list) t.on = false; }
    float hard() const { return 1.0f + 0.13f * (float)world; }

    void newGame()
    {
        const uint32_t s = seed; *this = Game(); seed = s * 31 + 7; state = State::Fly; change = 0.5f;
        for (int i = 0; i < 6; ++i) scenery(12.0f + i * 7);
    }
    void enter(int w) { world = w; wave = 0; step = 0; bossOn = false; bossDead = 0; clear(foe); clear(bullet); clear(block); for (int i = 0; i < 6; ++i) scenery(12.0f + i * 7); }

    int tick(float dt)
    {
        if (state != State::Fly) { time += dt; if (state == State::Idle) way += kScroll * dt; return 0; }
        int e = 0;
        time += dt; song += dt; way += kScroll * dt;
        safe = std::fmax(0, safe - dt); shake = std::fmax(0, shake - dt); change = std::fmax(0, change - dt); ring = std::fmax(0, ring - dt);
        if ((chainLeft -= dt) <= 0) chain = 1;

        // your ship: goes to the place of the knob, leans while it moves
        const float to = limit(steer, -1, 1) * kLane, v = limit((to - x) * 11.0f, -30, 30);
        x += v * dt; bank += (limit(v / 17.0f, -1, 1) - bank) * limit(dt * 10, 0, 1);

        beat += dt;
        if (beat >= kSixteenth) { beat -= kSixteenth; e |= kStep | onStep(); ++step; }
        e |= weapons(dt) | moveFoes(dt) | moveBullets(dt);

        for (Blast& b : blast) if (b.on) { b.age += dt; b.d -= kScroll * 0.6f * dt; if (b.age > 0.55f) b.on = false; }
        for (Block& b : block) if (b.on)
        {
            const bool ahead = b.d > kMe;
            b.d -= kScroll * dt;
            if (b.full > b.tall && b.d < 38) b.tall = std::fmin(b.full, b.tall + 14 * dt);                  // grows out of the ground
            if (b.lift > 3 && ahead && b.d <= kMe && std::fabs(b.x - x) < b.w - 2.5f) { points += 500; e |= kPodE; }      // through an arch
            if (b.d + b.l < 3.0f) { b.on = false; continue; }
            if (b.tall > 2.0f && b.lift < 3 && b.d < kMe + 0.5f && b.d + b.l > kMe - 0.5f && std::fabs(b.x - x) < b.w + 0.6f) { const int o = hurt(); if (o) ++walls; e |= o; }
        }
        for (Pod& p : pod) if (p.on)
        {
            p.d -= 7.0f * dt; p.x += std::sin((float)time * 2) * dt * 1.5f;
            if (std::fabs(p.d - kMe) < 1.6f && std::fabs(p.x - x) < 2.3f) { p.on = false; e |= kPodE; points += 200; if (p.what == 0) power = power < 3 ? power + 1 : 3; else if (p.what == 1) shield = shield < kShield ? shield + 1 : kShield; else bombs = bombs < kBombs ? bombs + 1 : kBombs; }
            else if (p.d < 3) p.on = false;
        }
        if (bossDead > 0 && (bossDead -= dt) <= 0) { enter(world + 1); change = 1.0f; e |= kNewWorld; }
        else if (bossDead > 0 && bossDead < 0.5f) change = std::fmax(change, 1.0f - bossDead);
        return e;
    }

    bool danger(const Bullet& b) const { return std::fabs(b.x - x) < 0.95f && std::fabs(b.d - kMe) < 0.9f; }
    const Foe* boss() const { for (const Foe& f : foe) if (f.on && f.kind == Boss) return &f; return nullptr; }

private:
    void boom(float bx, float bd, float bh, float size) { if (Blast* b = free(blast)) { b->x = bx; b->d = bd; b->h = bh; b->size = size; } }
    int hurt()
    {
        if (safe > 0 || state != State::Fly) return 0;
        safe = 1.7f; shake = 0.45f; --shield; chain = 1; boom(x, kMe, kHigh, 1.0f);
        if (power > 1) --power;
        if (shield > 0) return kHurt;
        state = State::Over; boom(x - 1, kMe, kHigh, 1.6f); boom(x + 1, kMe + 1, kHigh, 1.6f);
        return kHurt | kOver;
    }
    void scenery(float d)
    {
        Block* b = free(block); if (!b) return;
        const bool city = world % 3 == 2;
        b->seed = seed ^ (uint32_t)(way * 97); b->d = d; b->x = (random() * 2 - 1) * 20; b->w = city ? 1.3f + random() * 1.4f : 1.2f + random() * 1.3f; b->l = city ? 1.6f + random() * 2 : b->w * 1.7f;
        b->tall = std::fabs(b->x) < kLane + 3 ? 0.5f + random() * 1.2f : 1.5f + random() * 4; b->top = city ? 1.0f : 0.45f + random() * 0.2f;
    }
    void pillar(float px, float d, float tall, bool grows = false)
    {
        if (Block* b = free(block)) { b->pillar = true; b->x = px; b->d = d; b->w = 1.45f; b->l = 2.7f; b->full = tall; b->tall = grows ? 0.3f : tall; b->top = 1; b->seed = seed; }
    }
    Foe* add(int kind, float fx, float d, int path, float phase = 0)
    {
        static const int kHp[5] = { 2, 4, 3, 16, 8 };
        Foe* f = free(foe); if (!f) return nullptr;
        f->kind = kind; f->x = f->from = fx; f->d = d; f->h = kind == Gun ? 0.35f : kHigh; f->path = path; f->phase = phase; f->hp = f->most = kind == Boss ? 0 : kHp[kind] + (kind > Mine ? world * 2 : world / 2);
        return f;
    }

    int onStep()
    {
        int e = 0;
        if (fire)                                // the guns sound on the sixteenths
        {
            e |= kShoot;
            const auto shoot = [&](float sx, float vx) { if (Shot* s = free(shot)) { s->x = x + sx; s->d = kMe + 1.2f; s->vx = vx; } };
            shoot(-0.45f, 0); shoot(0.45f, 0);
            if (power > 1) { shoot(-1.0f, -3.0f); shoot(1.0f, 3.0f); }
            if (power > 2 && step % 2 == 0) { shoot(-1.0f, -9.0f); shoot(1.0f, 9.0f); }
        }
        if (step % 9 == 0) scenery(kFar - 12);
        if (!bossOn && bossDead <= 0 && step % 32 == 8) { if (wave < kWaves) newWave(wave++); else { bool left = false; for (const Foe& f : foe) left |= f.on; if (!left || step % 96 == 72) { callBoss(); e |= kBossIn; } } }
        if (!bossOn && bossDead <= 0 && step % 32 == 24 && wave > 1) escort(wave - 1);          // between two waves comes a smaller group, so that more is in the air at once
        if (step % 2 == 0) for (Foe& f : foe) if (f.on) attack(f);
        return e;
    }

    void newWave(int n)
    {
        static const char* const kPlan[3] = { "VDPLGSTAVDGPLVSQTAGDLPVT", "MVPGTDALQSGPTVMDQLGATSVM", "WDPVTGASMLWTDPGVASTWDPVT" };
        const char what = kPlan[world % 3][n];
        const float side = random() < 0.5f ? -1.f : 1.f, mid = (random() * 2 - 1) * 5;
        const int more = world > 3 ? 2 : world / 2;
        switch (what)
        {
        case 'V': for (int i = -2 - more / 2; i <= 2 + more / 2; ++i) add(Dart, mid + i * 2.1f, kFar + std::abs(i) * 2.2f, 0); break;                   // arrow
        case 'L': for (int i = 0; i < 7 + more; ++i) add(Dart, 0, kFar + i * 2.6f, 1, side > 0 ? 0.f : 3.14159f); break;                               // snake
        case 'S': for (int i = 0; i < 4 + more; ++i) { add(Dart, side * (15 + i * 2.0f), kFar - 14 + i * 2, 2); } break;                                 // from the side
        case 'D': for (int i = 0; i < 4 + more; ++i) add(Disc, -6.0f + i * 4.0f, kFar + (i & 1) * 4.0f, 3, i * 1.3f); break;
        case 'M': { const int gap = (int)(random() * 6) + 1; for (int i = 0; i < 9; ++i) if (i != gap && i != gap - 1) add(Mine, -11.0f + i * 2.75f, kFar, 4); } break;      // a wall with a gap
        case 'T': add(Tank, side * 5, kFar, 5); if (world > 1) add(Tank, -side * 6, kFar + 8, 5); add(Dart, -side * 3, kFar + 3, 0); add(Dart, -side * 5, kFar + 5, 0); break;
        case 'G': for (int i = 0; i < 3 + more; ++i) add(Gun, (random() * 2 - 1) * 9, 44.0f + i * 7, 6); break;
        case 'P': for (int i = 0; i < 5; ++i) { const float at = (i & 1 ? side : -side) * (1.5f + random() * 5); pillar(at, 46.0f + i * 11.0f, 9); if (world > 1 || i % 3 == 2) pillar(at > 0 ? at - 9.5f : at + 9.5f, 46.0f + i * 11.0f, 7.5f); } break;      // slalom
        case 'A': for (int i = 0; i < 3; ++i) { const float at = (random() * 2 - 1) * 5.5f, d = 46.0f + i * 14; pillar(at - 5.2f, d, 4.6f); pillar(at + 5.2f, d, 4.6f); if (Block* b = free(block)) { b->x = at; b->d = d - 0.05f; b->w = 7.4f; b->l = 2.5f; b->lift = 4.6f; b->tall = 1.2f; b->top = 1; b->seed = seed; } } break;      // arches
        case 'Q': for (int i = 0; i < 6; ++i) pillar(i % 3 == 1 ? limit(x, -9, 9) : (random() * 2 - 1) * 10, 48.0f + i * 8, 8, true); break;      // these come out of the ground
        case 'W': for (int row = 0; row < 3; ++row) { const float at = (random() * 2 - 1) * 7; for (int s = -1; s <= 1; s += 2) if (Block* b = free(block)) { b->w = 5.5f; b->x = at + s * (5.5f + 3.1f); b->d = 46.0f + row * 13; b->l = 1.8f; b->tall = 4.0f; b->top = 1; b->seed = seed; } } break;    // gates between towers
        }
    }
    // The groups between the waves. After waves with walls and pillars only a few come, and from straight ahead: there has to be room to get out of the way.
    void escort(int n)
    {
        static const char* const kPlan[3] = { "ocxvozmoxvcoxzvmocxovzco", "xocvzxomcvoxczovxmcozvxo", "zxcovxzocmvxozcxvozcmxoz" };
        static const char* const kMain[3] = { "VDPLGSTAVDGPLVSQTAGDLPVT", "MVPGTDALQSGPTVMDQLGATSVM", "WDPVTGASMLWTDPGVASTWDPVT" };
        const char before = kMain[world % 3][n]; const float side = random() < 0.5f ? -1.f : 1.f, mid = (random() * 2 - 1) * 4; const int more = world > 3 ? 2 : world / 2;
        if (before == 'P' || before == 'A' || before == 'Q' || before == 'W' || before == 'M') { for (int i = 0; i < 3 + more; ++i) add(Dart, mid, kFar + i * 2.4f, 0); return; }      // one behind the other
        switch (kPlan[world % 3][n])
        {
        case 'o': for (int i = 0; i < 6 + more; ++i) { const float a = i * 6.2832f / (float)(6 + more); add(Dart, mid + std::cos(a) * 4.0f, kFar + 4 + std::sin(a) * 4.0f, 0); } break;      // ring
        case 'x': for (int i = 0; i < 4 + more; ++i) { add(Dart, 0, kFar + i * 2.8f, 1, 0); add(Dart, 0, kFar + i * 2.8f, 1, 3.14159f); } break;                                      // two snakes that cross
        case 'z': for (int i = 0; i < 3 + more; ++i) { add(Dart, 15 + i * 2.0f, kFar - 14 + i * 2, 2); add(Dart, -15 - i * 2.0f, kFar - 14 + i * 2, 2); } break;                         // from both sides
        case 'c': for (int i = 0; i < 3; ++i) add(Disc, -7.0f + i * 7.0f, kFar + (i == 1 ? 0 : 4), 3, i * 2.1f); for (int i = 0; i < 2 + more; ++i) add(Dart, side * (4 + i * 2.0f), kFar + 8, 0); break;
        case 'm': for (int i = 0; i < 4; ++i) add(Mine, mid + (i - 1.5f) * 4.6f, kFar + (i & 1) * 5.0f, 4); for (int i = -1; i <= 1; ++i) add(Dart, i * 3.0f, kFar + 14, 0); break;
        default:  for (int i = -2; i <= 2; ++i) add(Dart, mid - i * 2.1f, kFar + (2 - std::abs(i)) * 2.2f, 0); add(Dart, mid, kFar + 9, 0); break;                                        // arrow the other way round
        }
    }
    void callBoss() { bossOn = true; if (Foe* f = add(Boss, 0, kFar + 6, 7)) { static const int kHp[3] = { 210, 260, 310 }; f->hp = f->most = kHp[world % 3] + (world / 3) * 120; f->h = kHigh; } }

    void aim(const Foe& f, float turn, float speed, float off = 0)
    {
        Bullet* b = free(bullet); if (!b) return;
        const float dx = x - (f.x + off), dd = kMe - f.d, a = std::atan2(dx, -dd) + turn;
        b->x = f.x + off; b->d = f.d - 0.8f; b->h = f.h; b->vx = std::sin(a) * speed; b->vd = -std::cos(a) * speed; b->look = f.kind == Gun || f.kind == Boss;
    }
    void attack(Foe& f)                                   // on every eighth
    {
        const float speed = 13.0f + 1.6f * (float)world; const int n = step / 2;
        if (f.kind == Boss)
        {
            if (f.d > 31) return;
            const bool wild = f.hp * 2 < f.most;
            if (world % 3 == 0) { if (n % 4 == 0) for (int i = -2; i <= 2; ++i) aim(f, i * 0.20f, speed); if (wild && n % 4 == 2) { aim(f, 0, speed * 1.25f, -4); aim(f, 0, speed * 1.25f, 4); } if (n % 32 == 30) { add(Dart, -9, kFar, 0); add(Dart, 9, kFar, 0); } }
            else if (world % 3 == 1) { const float a = std::sin(n * 0.42f) * 0.85f; aim(f, a, speed, -4.5f); aim(f, -a, speed, 4.5f); if (n % (wild ? 8 : 16) == 0) for (int i = -3; i <= 3; ++i) aim(f, i * 0.17f + 0.085f, speed * 0.85f); }
            else { for (int i = -1; i <= 1; ++i) aim(f, i * 0.55f + std::sin(n * 0.3f) * 0.3f, speed * 0.95f); if (n % 8 == 4) { aim(f, 0, speed * 1.5f); if (wild) { aim(f, 0.12f, speed * 1.5f); aim(f, -0.12f, speed * 1.5f); } } if (n % 32 == 16) for (int i = 0; i < 3; ++i) add(Mine, -8.0f + i * 8.0f, kFar, 4); }
            return;
        }
        if (f.d > 38 || f.d < 17) return;
        const float want = f.kind == Dart ? 0.022f : f.kind == Disc ? 0.05f : 0;       // more of them are in the air, so each one shoots less
        if (f.kind == Tank) { if (n % 5 == 0) { aim(f, 0, speed, -1.5f); aim(f, 0, speed, 1.5f); } }
        else if (f.kind == Gun) { if (n % 7 == 0) aim(f, 0, speed); }
        else if (random() < want * hard()) aim(f, 0, speed);
    }

    int damage(Foe& f, int n)
    {
        f.hp -= n; f.flash = 0.09f;
        if (f.hp > 0) return kHit;
        static const int kWorth[6] = { 100, 150, 80, 600, 300, 10000 };
        points += kWorth[f.kind] * chain; if (points > 9999999) points = 9999999;
        chain = chain < 8 ? chain + 1 : 8; chainLeft = 1.6f; ++kills;
        f.on = false;
        if (f.kind == Boss)
        {
            for (int i = 0; i < 9; ++i) boom(f.x + (random() * 2 - 1) * 6, f.d + (random() * 2 - 1) * 3, f.h + random() * 2, 1.4f + random());
            clear(bullet); shake = 0.8f; bossOn = false; bossDead = 3.0f; safe = 4.0f; if (shield < kShield) ++shield;
            for (Foe& o : foe) if (o.on) { o.on = false; boom(o.x, o.d, o.h, 1); }
            return kBigKill | kBossDead;
        }
        boom(f.x, f.d, f.h, f.kind == Tank ? 1.9f : 1.0f);
        if (f.kind == Tank || (kills % 18 == 0)) if (Pod* p = free(pod)) { p->x = limit(f.x, -9, 9); p->d = f.d; p->what = f.kind == Tank ? (power < 3 ? 0 : 1 + (kills & 1)) : 1 + (kills / 18 & 1); }
        return f.kind == Tank || f.kind == Gun ? kBigKill : kKill;
    }
    static float width(int kind) { static const float w[6] = { 1.25f, 1.4f, 1.2f, 2.5f, 1.4f, 5.2f }; return w[kind]; }

    int weapons(float dt)
    {
        int e = 0;
        for (Shot& s : shot) if (s.on)
        {
            s.d += 48 * dt; s.x += s.vx * dt;
            if (s.d > 36) { s.on = false; continue; }
            for (Block& b : block) if (b.on && b.tall > 3.9f && b.lift < 3 && s.d > b.d && s.d < b.d + b.l + 0.6f && std::fabs(s.x - b.x) < b.w) s.on = false;
            for (Foe& f : foe) if (s.on && f.on && std::fabs(f.d - s.d) < 1.1f && std::fabs(f.x - s.x) < width(f.kind)) { s.on = false; e |= damage(f, 1); if (e & kHit) boom(s.x, s.d, f.h, 0.25f); }
        }
        // the bomb: falls 13 units ahead and clears sky and ground around it
        if (bomb && !bombWas && bombs > 0 && bombAt <= 0) { --bombs; bombAt = 0.4f; bombX = x; e |= kBombDrop; }
        bombWas = bomb;
        if (bombAt > 0 && (bombAt -= dt) <= 0)
        {
            ring = 0.6f; ringX = bombX; ringD = kMe + 13; shake = 0.35f; e |= kBombE; clear(bullet);
            for (int i = 0; i < 6; ++i) boom(bombX + std::cos(i * 1.05f) * 4.5f, ringD + std::sin(i * 1.05f) * 4.5f, 1, 1.7f);
            for (Foe& f : foe) if (f.on && std::fabs(f.x - bombX) < 9 && std::fabs(f.d - ringD) < 13) e |= damage(f, 14);
        }
        return e;
    }

    bool inWall(float px, float d) const { for (const Block& b : block) if (b.on && b.tall > 3.9f && b.lift < 3 && d > b.d && d < b.d + b.l && std::fabs(b.x - px) < b.w) return true; return false; }
    int moveFoes(float dt)
    {
        int e = 0; const float fast = hard();
        for (Foe& f : foe) if (f.on)
        {
            f.age += dt; f.flash -= dt; const float before = f.x;
            switch (f.path)
            {
            case 0: f.d -= 17 * fast * dt; if (f.d < 30) f.x += limit(x - f.x, -1, 1) * 2.2f * dt; break;
            case 1: f.d -= 14 * fast * dt; f.x = std::sin(f.d * 0.17f + f.phase) * 9; break;
            case 2: f.d -= 11 * fast * dt; f.x -= (f.from > 0 ? 1.f : -1.f) * (f.d > 14 ? 9.0f : 2.0f) * dt; break;
            case 3: f.d -= (f.age < 2.2f ? 13.0f : f.age < 5.0f ? 1.5f : 17.0f) * dt; f.x = f.from + std::sin(f.age * 1.8f + f.phase) * 4; break;     // waits a while in the middle
            case 4: f.d -= 12 * dt; break;
            case 5: f.d -= (f.age < 2.0f ? 13.0f : f.age < 9.0f ? 0.8f : 9.0f) * dt; f.x += limit(x - f.x, -1, 1) * 1.6f * dt; break;
            case 6: f.d -= kScroll * dt; break;
            default: if (f.d > 21) f.d -= 9 * dt; f.x = std::sin(f.age * (0.55f + 0.05f * world)) * 7.5f; break;
            }
            if (dt > 0) f.bank += (limit((f.x - before) / dt / 8, -1, 1) - f.bank) * limit(dt * 8, 0, 1);
            if (f.d < 3) { f.on = false; continue; }
            if (f.kind == Dart && f.d < 40 && inWall(f.x, f.d)) { f.on = false; boom(f.x, f.d, f.h, 1); continue; }
            if (f.kind != Gun && f.kind != Boss && std::fabs(f.d - kMe) < 1.1f && std::fabs(f.x - x) < width(f.kind) + 0.45f) { e |= hurt(); if (safe > 1.6f) e |= damage(f, 30); }
        }
        return e;
    }
    int moveBullets(float dt)
    {
        int e = 0;
        for (Bullet& b : bullet) if (b.on)
        {
            b.x += b.vx * dt; b.d += b.vd * dt; b.h += (kHigh - b.h) * limit(dt * 4, 0, 1);
            if (b.d < 3 || b.d > kFar || std::fabs(b.x) > 30) b.on = false;
            else if (danger(b)) { b.on = false; e |= hurt(); }
            else if (inWall(b.x, b.d)) b.on = false;
        }
        return e;
    }
};

// A pilot for the demonstration and for the tests: looks for a place without danger, and for something to hit
struct Pilot
{
    float want = 0, left = 0; float care = 1;             // care: how much it sees coming
    void fly(Game& g, float dt)
    {
        g.fire = true; if ((left -= dt) <= 0)
        {
            left = 0.09f; float best = 1e9f;
            for (int i = -10; i <= 10; ++i)
            {
                const float at = i * 1.05f; float bad = std::fabs(at - g.x) * 0.05f + std::fabs(at) * 0.02f;
                const auto see = [&](float ox, float od, float vx, float vd, float w) { if (vd > -1) return; const float t = (kMe - od) / vd; if (t < -0.12f || t > 1.3f * care) return; if (std::fabs(ox + vx * t - at) < w) bad += 3.0f / (t + 0.25f); };
                for (const Bullet& b : g.bullet) if (b.on) see(b.x, b.d, b.vx, b.vd, 1.5f);
                for (const Foe& f : g.foe) if (f.on && f.kind != Gun) { if (f.kind != Boss) see(f.x, f.d, 0, -14, 2.4f); if (f.d > 12 && f.d < 46 && std::fabs(f.x - at) < 1.2f) bad -= f.kind == Tank || f.kind == Boss ? 0.9f : 0.5f; }
                for (const Block& b : g.block) if (b.on && b.lift < 3 && b.full > 2 && b.d < kMe + 2.5f && b.d + b.l > kMe - 0.8f && (b.x - g.x) * (at - g.x) > 0 && std::fabs(at - g.x) > std::fabs(b.x - g.x) - 2.2f) bad += 9;      // do not turn into the one beside you
                for (const Block& b : g.block) if (b.on && b.lift < 3 && std::fmax(b.tall, b.full) > 2) see(b.x, b.d + b.l * 0.5f, 0, -kScroll, b.w + 1.7f);
                for (const Pod& p : g.pod) if (p.on && p.d < 30 && std::fabs(p.x - at) < 1.2f) bad -= 1.2f;
                if (bad < best) { best = bad; want = at / kLane; }
            }
        }
        g.steer += Game::limit(want - g.steer, -3.2f * dt, 3.2f * dt);
        const Foe* b = g.boss(); int guns = 0, near_ = 0; for (const Foe& f : g.foe) if (f.on && f.d > 15 && f.d < 32) { guns += f.kind == Gun; near_ += f.kind == Tank; }
        g.bomb = (guns >= 2 || near_ > 0 || b) && g.bombs > 0 && std::fmod(g.time, 1.0) < 0.1;
    }
};

} // namespace space
