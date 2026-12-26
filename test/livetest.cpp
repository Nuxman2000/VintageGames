// The whole plugin with the real drawing thread, against a piece of memory that stands for the MPC's screen (method of Vintage Games, test/roadtest.cpp).
//   livetest PAGES OUTDIR WAY   WAY: 0 screen only, 1 own buffer shown all the time (One+), 2 own buffer shown when the page changes (Live III), 3 and 4: the same with a screen that is not turned
// PAGES: folder with pg0.rgb to pg7.rgb (test/preview_page.py). MPC_PLUGIN_FOLDER: a folder with Content/ in it.
// Compile with -DSCREENDRAW_TEST -Itest/fake -Iframework. A sheet with all pictures shows how the pages look.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define NOMINMAX
#include <windows.h>
#undef near
#undef far
#undef small
static std::vector<uint32_t> g_fb; static uint32_t* g_src = nullptr; static std::string g_maps;
static std::FILE* fakeOpen(const char* p, const char* m) { return std::fopen(std::strcmp(p, "/proc/self/maps") ? p : g_maps.c_str(), m); }
static void* fakeMap() { return g_fb.data(); }
#define TEST_OWN_MAPS 1
static void* secondMap() { return g_src; }
static void dropMap(void*) {}
#define fopen fakeOpen
#include "../src/screendraw.cpp"
#undef fopen
#undef near
#undef far
#include "mpc_plugin.h"
#define private public
#include "VintageGames.cpp"
#undef private

#ifndef TEST_CX
#define TEST_CX 18
#endif
static int g_strip = 0;
static constexpr int LW = 1280, LH = 800, TOP = 110, CX = TEST_CX, CY = 6 + TOP, CW = kScreenW, CH = kScreenH;
static std::vector<uint8_t> g_page; static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)
static bool g_flat = false;
static size_t at(int x, int y) { return g_flat ? (size_t)(y * LW + x) : (size_t)((LW - 1 - x) * LH + y); }
static uint32_t page(int x, int y) { if (x < g_strip && y >= 335) return 0xff2f2f34u; if (y < TOP || y >= TOP + 628) return 0xff202020u; const uint8_t* p = &g_page[(size_t)((y - TOP) * LW + x) * 3]; return 0xff000000u | (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]; }
static void show(uint32_t* to, bool open) { for (int x = 0; x < LW; ++x) for (int y = 0; y < LH; ++y) to[at(x, y)] = open ? page(x, y) : 0xff334455u; }
static int changed(const uint32_t* in, bool open, bool all) { int n = 0; for (int x = 0; x < LW; ++x) for (int y = 0; y < LH; ++y) if ((all || x < CX || x >= CX + CW || y < CY || y >= CY + CH) && in[at(x, y)] != (open ? page(x, y) : 0xff334455u)) ++n; return n; }
static void waitMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
static void save(const std::string& name) { std::FILE* f = std::fopen(name.c_str(), "wb"); if (!f) return; std::fprintf(f, "P6 %d %d 255\n", LW, 628); std::vector<uint8_t> o; for (int y = TOP; y < TOP + 628; ++y) for (int x = 0; x < LW; ++x) { const uint32_t v = g_fb[at(x, y)]; o.push_back((uint8_t)(v >> 16)); o.push_back((uint8_t)(v >> 8)); o.push_back((uint8_t)v); } std::fwrite(o.data(), 1, o.size(), f); std::fclose(f); }
static std::atomic<int> g_renamed{ 0 };
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { if (op == audioMasterUpdateDisplay) ++g_renamed; return op == audioMasterVersion ? 2400 : 0; }

int main(int argc, char** argv)
{
    if (argc < 4) return 1; const std::string out = argv[2]; const std::string w = argv[3]; g_strip = w[0] == '5' ? 10 : w[0] == '6' ? 30 : 0; g_flat = !g_strip && w[0] >= '3'; const int way = g_strip ? 0 : std::atoi(argv[3]) - (g_flat ? 2 : 0);      // 5: One+ with its strip, 6: a strip that covers the edge of the canvas
    if (HMODULE mm = LoadLibraryA("winmm.dll")) if (auto fine = (UINT(WINAPI*)(UINT))(void*)GetProcAddress(mm, "timeBeginPeriod")) fine(1);
    const float usual = 0.70f;                              // the default, -12 dB
    auto load = [&](int p) { std::vector<uint8_t> in(1280 * 628 * 3); std::FILE* f = std::fopen((std::string(argv[1]) + "/pg" + std::to_string(p) + ".rgb").c_str(), "rb"); if (!f || std::fread(in.data(), 1, in.size(), f) != in.size()) { std::printf("FAIL page %d is missing\n", p); std::exit(1); } std::fclose(f); g_page.swap(in); }; load(7);
    if (std::FILE* f = std::fopen((out + "/fb" + w + ".bin").c_str(), "wb")) std::fclose(f);
    const size_t bytes = (size_t)LW * LH * 4; g_src = (uint32_t*)VirtualAlloc((void*)0x20000000, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (!g_src) return 1;
    g_fb.assign((size_t)LW * LH, 0); _putenv(("SCREENDRAW_FAKE_FB=" + out + "/fb" + w + ".bin" + (g_flat ? ",1280,800" : ",800,1280")).c_str()); g_maps = out + (way == 0 ? "/none.txt" : "/maps" + w + ".txt");
    if (way) if (std::FILE* f = std::fopen(g_maps.c_str(), "wb")) { const unsigned a = (unsigned)(uintptr_t)g_src; std::fprintf(f, "%x-%x rw-s 00000000 00:06 1 /dev/dri/card0\n", a, a + (unsigned)bytes); std::fclose(f); }

    AEffect* e = VSTPluginMain(host); auto& v = *(VintageGames*)(mpc::Plugin*)e->object; const int B = 128; std::vector<float> l(B), r(B); float* o[2] = { l.data(), r.data() };
    e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f); e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
    const auto t0 = std::chrono::steady_clock::now(); double done = 0, energy = 0, worst = 0; long samples = 0; float peak = 0; int n = 0, looks = 0, still = 0, bad = 0; std::vector<uint32_t> before;
    auto open = [&](bool yes) { pthread_mutex_lock(&S.mtx); show(g_src, yes); show(g_fb.data(), yes); pthread_mutex_unlock(&S.mtx); };
    std::function<void()> play;                           // what the player does, before every block
    auto run = [&](double sec) { const double end = done + sec; while (done < end) {
        if (play) play(); const auto a = std::chrono::steady_clock::now(); e->processReplacing(e, nullptr, o, B); worst = std::max(worst, std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count()); done += B / 44100.0; ++n;
        for (int i = 0; i < B; ++i) { if (!std::isfinite(l[i]) || !std::isfinite(r[i])) ++bad; peak = std::max(peak, std::max(std::fabs(l[i]), std::fabs(r[i]))); energy += l[i] * l[i] + r[i] * r[i]; } samples += 2 * B;
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); if (done > now) waitMs((int)((done - now) * 1000)); else if (now - done > 0.2) done = now;
        if ((way == 1 && n % 6 == 0) || (way == 2 && n % 28 == 0)) { pthread_mutex_lock(&S.mtx); std::memcpy(g_fb.data(), g_src, bytes); pthread_mutex_unlock(&S.mtx); }
        if (n % 30 == 0) { std::vector<uint32_t> is; pthread_mutex_lock(&S.mtx); for (int x = CX + 20; x < CX + 740; x += 7) for (int y = CY + 70; y < CY + CH - 20; y += 9) is.push_back(g_fb[at(x, y)]); pthread_mutex_unlock(&S.mtx); ++looks; still += is == before; before = is; } } };
    auto fresh = [&] { energy = 0; samples = 0; peak = 0; looks = still = 0; worst = 0; };
    auto loud = [&] { return std::sqrt(energy / (double)std::max(1L, samples)); };
    auto pad = [&](int note, bool down) { VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.midiData[0] = (char)(down ? 0x90 : 0x80); m.midiData[1] = (char)note; m.midiData[2] = 100; VstEvents ev{}; ev.numEvents = 1; ev.events[0] = (VstEvent*)&m; e->dispatcher(e, effProcessEvents, 0, 0, &ev, 0); };
    auto choose = [&](int g) { static const int kPageOf[5] = { 7, 2, 5, 6, 4 }; e->setParameter(e, kPage, kPageOf[g] / (float)(kNumPages - 1)); run(0.02); load(kPageOf[g]); open(true); };
    char st[200];
    // What the MPC writes when a Q-Link (1-16) is turned
    auto text = [&](int op, int link) { char t[256] = {}; e->dispatcher(e, op, kKnob0 + link - 1, 0, t, 0); return std::string(t); };
    auto named = [&](int link, const char* name) { const std::string is = text(effGetParamName, link); const bool ok = is == name; if (!ok) std::printf("INFO Q-Link %d is called %s, not %s\n", link, is.c_str(), name); return ok; };
    CHECK(named(13, "Knob 13"), "before the first block: the declared names");

    open(false); run(0.6); CHECK(changed(g_fb.data(), false, true) == 0, "another page open: nothing is drawn"); CHECK(named(13, "Volume") && named(9, "Music") && named(1, "Not Used") && g_renamed == 1, "start page: Q-Links named, the MPC was told %d times", (int)g_renamed);
    e->setParameter(e, kPage, 1 / (float)(kNumPages - 1)); run(0.1); CHECK(named(13, "Left Paddle") && named(1, "Right Paddle") && named(14, "Computer") && named(9, "Players") && text(effGetParamDisplay, 9) == "1 Player", "Scope Tennis: %s = %s", text(effGetParamName, 9).c_str(), text(effGetParamDisplay, 9).c_str());
    e->setParameter(e, kPage, 3 / (float)(kNumPages - 1)); run(0.1); CHECK(named(1, "Steering") && named(2, "Steer Mode") && named(5, "Traffic") && text(effGetParamDisplay, 1) == "CENTRE", "Coast Run: %s = %s", text(effGetParamName, 1).c_str(), text(effGetParamDisplay, 1).c_str());
    e->setParameter(e, kHelpSeen, 1); choose(0); run(1.0); scr_status(st, sizeof st); std::printf("INFO %s\n", st); CHECK(changed(g_fb.data(), true, true) > 300000, "Astro Slay is on the screen"); CHECK(changed(g_fb.data(), true, false) == 0, "nothing changes beside the canvas"); if (g_strip) { int on = 0; pthread_mutex_lock(&S.mtx); for (int x = 0; x < g_strip; ++x) for (int y = 335; y < LH; ++y) on += g_fb[at(x, y)] != page(x, y); pthread_mutex_unlock(&S.mtx); CHECK(on == 0, "the strip of the MPC is left alone (%d points)", on); } save(out + "/a_ready" + w + ".ppm");

    // Astro Slay: two pads are asked for, then it starts
    e->setParameter(e, kLvRun, 1); run(0.3); CHECK(v.live_.learn_ == 1 && !v.live_.running_, "START asks for the pads"); CHECK(named(1, "Ship") && named(13, "Volume") && named(9, "Speed") && text(effGetParamDisplay, 13).find("12") != std::string::npos && text(effGetParamDisplay, 9) == "Normal", "Astro Slay: %s = %s", text(effGetParamName, 13).c_str(), text(effGetParamDisplay, 13).c_str()); save(out + "/a_learn" + w + ".ppm");
    pad(40, true); run(0.05); pad(40, true); run(0.05); CHECK(v.live_.learn_ == 2, "the same pad twice counts once"); pad(43, true); run(0.05); CHECK(v.live_.running_ && v.getInt(kLvNote0 + 2) == 44, "two pads learned, the game runs");
    e->setParameter(e, kKnob0, 0.8f); run(0.05); CHECK(std::fabs(v.get(kLvLeft) - 80) < 0.5f, "the bottom Q-Link steers (%.1f)", v.get(kLvLeft)); e->setParameter(e, kLvLeft, 0.3f); run(0.6); CHECK(std::fabs(v.get(kKnob0) - 30) < 0.5f, "after a rest it takes over the place of strip and finger (%.1f)", v.get(kKnob0));
    e->setParameter(e, kKnob0 + 12, 0.6f); run(0.05); CHECK(std::fabs(e->getParameter(e, kVolume) - 0.6f) < 0.005f, "the top Q-Link is the loudness"); e->setParameter(e, kKnob0 + 12, usual); run(0.05);
    run(2.0); CHECK(v.live_.loop_.ready(), "the music is ready");
    space::Pilot pilot; fresh(); play = [&] { pilot.fly(v.live_.as_, 0.0029f); e->setParameter(e, kLvLeft, v.live_.as_.steer * 0.5f + 0.5f); v.live_.as_.fire = true; }; run(6); play = nullptr;
    CHECK(v.live_.as_.points > 0, "points: %d", v.live_.as_.points); CHECK(still < looks / 4, "the picture moves (%d of %d looks the same)", still, looks); CHECK(loud() > 0.03, "loudness %.3f, peak %.2f", loud(), peak); std::printf("INFO longest block %.2f ms of 2.9\n", worst * 1000); save(out + "/a_play" + w + ".ppm"); scr_status(st, sizeof st); std::printf("INFO %s\n", st);
    e->setParameter(e, kLvMusic, 0); run(0.4); e->setParameter(e, kLvRun, 0); run(1.2); fresh(); run(0.5); CHECK(loud() < 0.001, "pause and music off: silent (%.5f)", loud()); e->setParameter(e, kLvMusic, 1);
    e->setParameter(e, kLvRun, 1); run(0.3); v.live_.as_.shield = 1; v.live_.as_.safe = 0; { const int before2 = v.live_.as_.points; (void)before2; } play = [&] { v.live_.as_.shield = std::min(v.live_.as_.shield, 1); }; for (int i = 0; i < 40 && v.live_.running_; ++i) run(0.5); play = nullptr; CHECK(v.live_.over_ && !v.getBool(kLvRun), "game over switches START off"); run(0.4); save(out + "/a_over" + w + ".ppm"); pad(40, true); run(0.1); CHECK(!v.live_.running_, "the shot pad does not start again at once"); run(1.0); pad(40, true); run(0.1); CHECK(v.live_.running_, "later it does");

    // Break Beat Box
    choose(1); run(1.5); CHECK(!v.live_.running_ && v.live_.game_ == 1, "another game: the old one stops"); save(out + "/b_ready" + w + ".ppm"); 
    // before START: turning the bottom Q-Link must not move the invisible finger control, which lies over the whole picture (the MPC would paint all of it anew)
    { const float f0 = v.get(kLvFingerL); int moved = 0; for (int k = 0; k < 30; ++k) { e->setParameter(e, kKnob0, 0.2f + 0.02f * k); run(0.1); moved += v.get(kLvFingerL) != f0; } run(1.5); moved += v.get(kLvFingerL) != f0; CHECK(!v.live_.running_ && moved == 0, "standing still: the Q-Link does not touch the finger control (%d times)", moved); }
    if (way) { int bare = 0; for (int k = 0; k < 12; ++k) { pthread_mutex_lock(&S.mtx); for (int x = CX; x < CX + CW; ++x) for (int y = CY; y < CY + CH; ++y) g_src[at(x, y)] = page(x, y); pthread_mutex_unlock(&S.mtx); waitMs(14); pthread_mutex_lock(&S.mtx); for (int x = CX; x < CX + CW; x += 7) for (int y = CY; y < CY + CH; y += 7) bare += (g_src[at(x, y)] & 0xFFFFFF) == 0x0B0E14; pthread_mutex_unlock(&S.mtx); run(0.12); }
        CHECK(bare == 0, "standing still: a bare canvas is covered within 14 ms (%d points)", bare); }
    pad(50, true); run(0.3); CHECK(v.live_.running_, "any pad starts"); pad(50, true); fresh();
    auto follow = [&] { const breakout::Ball* b = nullptr; for (const auto& q : v.live_.br_.ball) if (q.on && (!b || q.x > b->x)) b = &q; if (b) e->setParameter(e, kLvLeft, 1 - mpc::clamp((b->y - 60) / 400, 0.0f, 1.0f)); if (v.live_.br_.state == breakout::State::Ready && n % 100 == 0) pad(50, true); };
    play = follow; run(8); play = nullptr; CHECK(v.live_.br_.score > 0, "score %d", v.live_.br_.score); CHECK(still < looks / 4, "the picture moves (%d of %d the same)", still, looks); CHECK(v.live_.endless_.ready() && loud() > 0.03, "loudness %.3f, peak %.2f", loud(), peak); std::printf("INFO longest block %.2f ms of 2.9\n", worst * 1000); save(out + "/b_play" + w + ".ppm"); scr_status(st, sizeof st); std::printf("INFO %s\n", st);
    // the MPC paints over a part of the picture while the game runs: it has to be gone at once, wherever it is
    { play = follow; int left = 0; const int ex = CX + 610, ey = CY + 243; for (int k = 0; k < 6; ++k) { const int x0 = ex + k * 47, y0 = ey - 90 + k * 31; pthread_mutex_lock(&S.mtx); for (int x = x0; x < x0 + 40; ++x) for (int y = y0; y < y0 + 34; ++y) g_fb[at(x, y)] = g_src[at(x, y)] = 0xff12fe34u; pthread_mutex_unlock(&S.mtx); run(0.4); pthread_mutex_lock(&S.mtx); for (int x = x0; x < x0 + 40; ++x) for (int y = y0; y < y0 + 34; ++y) left += (g_fb[at(x, y)] & 0xFFFFFF) == 0x12fe34; pthread_mutex_unlock(&S.mtx); } play = nullptr; CHECK(left == 0, "what the MPC paints into the picture disappears (%d points left)", left); }
    // the Q-Link panel of the MPC slides in from the right over the edge of the picture and out again; with every step the MPC paints the bare canvas beside it
    if (way) { play = follow; int over = 0, bare = 0, looks2 = 0, stood = 0; std::vector<uint32_t> last; const uint32_t kPanel = 0xffc86432u;
        auto paint = [&](int from, int old) { pthread_mutex_lock(&S.mtx); for (int x = std::min(from, old) - 60; x < LW; ++x) for (int y = TOP; y < TOP + 628; ++y) g_src[at(x, y)] = x >= from ? kPanel : page(x, y); pthread_mutex_unlock(&S.mtx); };
        for (int turn = 0; turn < 3; ++turn) { int old = LW; for (int k = 0; k < 40; ++k) { const int from = k < 8 ? LW - 50 * (k + 1) : k < 32 ? LW - 400 : LW - 400 + 50 * (k - 31); if (from != old || k % 3 == 0) paint(from, old); old = from; run(0.05);
            pthread_mutex_lock(&S.mtx); std::memcpy(g_fb.data(), g_src, bytes); std::vector<uint32_t> is; for (int x = from; x < LW; x += 3) for (int y = TOP + 4; y < TOP + 620; y += 5) over += g_fb[at(x, y)] != kPanel; for (int x = CX; x < std::min(CX + CW, from) - 17; x += 3) for (int y = CY + 40; y < CY + CH - 8; y += 5) { bare += (g_fb[at(x, y)] & 0xFFFFFF) == 0x0B0E14; is.push_back(g_fb[at(x, y)]); } pthread_mutex_unlock(&S.mtx); ++looks2; stood += k > 9 && k < 31 && is == last; last = is; } }
        play = nullptr; run(0.3); CHECK(over == 0, "the Q-Link panel is never painted over (%d points)", over); CHECK(bare < looks2 * 60, "beside it no bare canvas (%d points in %d looks)", bare, looks2); CHECK(stood < 12, "beside it the game goes on (%d looks the same)", stood); int rest = 0; pthread_mutex_lock(&S.mtx); for (int x = CX + CW + 1; x < LW; ++x) for (int y = TOP; y < TOP + 628; ++y) rest += g_src[at(x, y)] != page(x, y); pthread_mutex_unlock(&S.mtx); CHECK(rest == 0, "nothing left of it"); }
    // The beam: a Q-Link is turned, so the MPC paints the bare canvas and brings that to the screen 60 times a second. The panel shows it line by
    // line within 16 ms, a turned one from the right edge on. How much of the canvas is still bare when its line is shown?
    if (way == 2) { play = follow; long bare = 0, all = 0; std::atomic<bool> end{ false }; std::vector<uint32_t> empty((size_t)LW * LH); show(empty.data(), true);
        std::thread mpc([&] { using C = std::chrono::steady_clock; auto next = C::now(); for (int k = 0; k < 150; ++k) { next += std::chrono::microseconds(16667); while (C::now() < next) std::this_thread::yield();
            if (k & 1) { pthread_mutex_lock(&S.mtx); std::memcpy(g_src, empty.data(), bytes); std::memcpy(g_fb.data(), g_src, bytes); ++scr_test_flip; pthread_mutex_unlock(&S.mtx); }
            const int lines = g_flat ? LH : LW, first = g_flat ? CY : LW - CX - CW, n2 = g_flat ? CH : CW; const auto t1 = C::now();
            for (int q = first + 2; q < first + n2 - 2; q += 6) { while (C::now() < t1 + std::chrono::microseconds((long long)(16000.0 * q / lines))) std::this_thread::yield(); for (int i = 9; i < (g_flat ? CW : CH) - 9; i += 14) { const uint32_t v = g_flat ? g_fb[at(CX + i, q)] : g_fb[at(LW - 1 - q, CY + i)]; bare += (v & 0xFFFFFF) == 0x0B0E14; ++all; } } } end = true; });
        while (!end) run(0.05); mpc.join(); play = nullptr; const double part = 100.0 * (double)bare / (double)all; CHECK(part < 1.0, "while MPC paints the bare canvas %.2f %% of it can be seen", part); open(true); run(0.4); }
    if (way == 0) { play = follow; run(14); play = nullptr; CHECK(v.live_.endless_.part() >= 1, "the second part of the music follows without a gap"); }

    { v.live_.br_.left[breakout::kFast] = 0; e->setParameter(e, kLvLeft, 0.3f); run(0.6); const float k = e->getParameter(e, kKnob0); e->setParameter(e, kKnob0, k + 0.1f); run(0.02); const float usualWay = v.get(kLvLeft) - 30; e->setParameter(e, kLvLeft, 0.3f); run(0.6);
      v.live_.br_.left[breakout::kFast] = 20; const float k2 = e->getParameter(e, kKnob0); e->setParameter(e, kKnob0, k2 + 0.1f); run(0.02); const float fast = v.get(kLvLeft) - 30; v.live_.br_.left[breakout::kFast] = 0; CHECK(std::fabs(usualWay - 10) < 0.5f && std::fabs(fast - 17) < 0.5f, "FASTER: the paddle goes %.0f instead of %.0f", fast, usualWay); }

    // Duo, one player against the computer
    choose(2); run(0.8); { const int told = g_renamed; CHECK(named(13, "Volume") && named(1, "Red Paddle") && named(5, "Players"), "Duo alone: names"); e->setParameter(e, kLvPlayers, 1); run(0.5); CHECK(g_renamed == told, "the players change: the page is not built anew while a finger may be on it"); pad(51, true); run(0.2); CHECK(v.live_.running_ && named(13, "Red Paddle") && named(1, "Blue Paddle") && g_renamed == told + 1, "two players play: top red, bottom blue"); e->setParameter(e, kLvRun, 0); run(0.2); }
    run(0.1); e->setParameter(e, kKnob0 + 12, 0.2f); e->setParameter(e, kKnob0, 0.7f); run(0.05); CHECK(std::fabs(v.get(kLvLeft) - 20) < 31 && v.get(kLvLeft) != v.get(kLvRight) && std::fabs(e->getParameter(e, kVolume) - usual) < 0.005f, "two players: top Q-Link left (%.0f), bottom right (%.0f), loudness stays", v.get(kLvLeft), v.get(kLvRight)); e->setParameter(e, kLvPlayers, 0); run(0.1); save(out + "/c_ready" + w + ".ppm"); pad(51, true); fresh(); play = [&] { const duel::Ball* b = nullptr; for (const auto& q : v.live_.du_.ball) if (q.on && (!b || q.x < b->x)) b = &q; if (b) e->setParameter(e, kLvLeft, 1 - mpc::clamp((b->y - 60) / 400, 0.0f, 1.0f)); }; run(8); play = nullptr;
    CHECK(v.live_.du_.score[0] + v.live_.du_.score[1] > 0, "score %d : %d", v.live_.du_.score[0], v.live_.du_.score[1]); CHECK(still < looks / 4, "the picture moves (%d of %d the same)", still, looks); CHECK(loud() > 0.03, "loudness %.3f, peak %.2f", loud(), peak); save(out + "/c_play" + w + ".ppm"); scr_status(st, sizeof st); std::printf("INFO %s\n", st);

    // Pinball
    choose(3); run(2.5); CHECK(v.live_.screen.ready(3), "the pictures of the table are loaded"); save(out + "/d_ready" + w + ".ppm"); pad(40, true); run(0.05); CHECK(v.live_.learn_ == 1 && !v.live_.running_, "pinball needs a third pad and asks"); CHECK(named(1, "Not Used") && named(13, "Volume"), "Pinball: names"); for (int q : { 40, 41, 43 }) { pad(q, true); run(0.05); pad(q, false); run(0.05); } run(0.3); CHECK(v.live_.running_ && v.getInt(kLvNote0 + 1) == 42, "three pads learned, it starts"); save(out + "/d_wait" + w + ".ppm"); pad(41, true); run(0.6); pad(41, false); run(0.8); CHECK(v.live_.pin_.game.waitingBall() < 0, "the ball pad shoots");
    pinball::Robot robot; fresh(); play = [&] { robot.step(v.live_.pin_.game, 0.0029f); }; run(10); play = nullptr; CHECK(v.live_.pin_.game.score > 0, "score %d", v.live_.pin_.game.score); CHECK(still < looks / 4, "the picture moves (%d of %d the same)", still, looks); CHECK(loud() > 0.03, "loudness %.3f, peak %.2f", loud(), peak); std::printf("INFO longest block %.2f ms of 2.9\n", worst * 1000); save(out + "/d_play" + w + ".ppm"); scr_status(st, sizeof st); std::printf("INFO %s\n", st);
    { auto& g = v.live_.pin_.game; const bool was = g.tilt; g.tilt = false; for (auto& q : g.ball) q = pinball::Ball(); auto& q = g.ball[0]; q.where = pinball::Where::Table; q.x = 335; q.y = 330; q.vx = -300; run(0.4); CHECK(g.ball[0].tunnel || g.ball[0].x < 218, "the magnet takes a ball into the tunnel"); run(2.0); g.tilt = was; }
    { auto& g = v.live_.pin_.game; const bool was = g.tilt, multi = g.multi; g.tilt = g.multi = false; for (auto& q : g.ball) q = pinball::Ball(); g.leftShots = 0; auto& q = g.ball[0]; q.where = pinball::Where::Ramp; q.ramp = 0; q.along = 1; q.speed = 700; run(0.45); save(out + "/d_hop" + w + ".ppm"); run(0.7); CHECK(q.where == pinball::Where::Record, "the left ramp: the ball rides on the record"); save(out + "/d_ride" + w + ".ppm"); run(0.9); CHECK(q.where == pinball::Where::Table && q.x < 218, "and falls into the small room"); g.tilt = was; g.multi = multi; }
    { v.live_.pin_.game.held[0] = false; pad(40, true); run(0.03); const bool up = v.live_.pin_.game.held[0]; pad(40, false); run(0.03); pad(43, true); run(0.03); CHECK(up && !v.live_.pin_.game.held[0] && v.live_.pin_.game.held[1], "left and right pad move their flippers"); pad(43, false); }
    pad(60, true); run(0.05); pad(61, true); run(0.05); pad(62, true); run(0.05); CHECK(v.live_.learn_ == 1, "three strange pads: it asks again"); e->setParameter(e, kLvLearn, 0); run(0.1); CHECK(v.live_.learn_ == 0, "LEARN PADS off ends that");

    // Beat Belt
    choose(4); run(1.5); CHECK(v.live_.screen.ready(4) && !v.live_.running_, "the pictures of the factory are loaded"); save(out + "/e_ready" + w + ".ppm"); pad(52, true); pad(52, false); run(0.2); CHECK(v.live_.choose_ && !v.live_.running_ && !v.getBool(kLvRun), "the first time it asks: pads or Q-Link"); save(out + "/e_ask" + w + ".ppm");
    run(0.6); CHECK(v.live_.choose_, "it waits for the answer"); e->setParameter(e, kKnob0, v.get(kKnob0) > 50 ? 0.3f : 0.7f); run(0.2); CHECK(!v.live_.choose_ && v.live_.running_ && v.live_.belt_.running && v.getInt(kLvControl) == 1, "turning the Q-Link chooses it and the game starts");
    { const int first = v.live_.belt_.g.sled; e->setParameter(e, kKnob0, first > 2 ? 0.0f : 1.0f); run(0.4); CHECK(v.live_.belt_.g.sled == (first > 2 ? 0 : 6), "the bottom Q-Link moves the sled (%d)", v.live_.belt_.g.sled);
      run(0.6); e->setParameter(e, kKnob0, 0.0f); run(1.0); const int at = v.live_.belt_.g.sled; e->setParameter(e, kKnob0, 0.32f); run(0.15); CHECK(v.live_.belt_.g.sled - at == 3, "a third of the Q-Link's way moves the sled three places (%d to %d)", at, v.live_.belt_.g.sled); }
    { belt::Play copy; belt::Robot br; const int turns0 = v.live_.belt_.g.height[0]; fresh(); pad(70, true); run(0.05); CHECK(v.live_.running_ && v.live_.belt_.g.height[0] == turns0, "with the Q-Link a pad does nothing"); play = [&] { copy.g = v.live_.belt_.g; copy.running = true; br.step(copy); e->setParameter(e, kLvLeft, copy.g.sled / 6.0f); }; run(24); play = nullptr; }
    CHECK(v.live_.belt_.g.caught >= 0 && v.live_.belt_.g.pads > 10, "pads came down: %d, score %d, missed %d", v.live_.belt_.g.pads, v.live_.belt_.g.score, v.live_.belt_.g.misses); CHECK(still < looks / 4, "the picture moves (%d of %d the same)", still, looks); CHECK(loud() > 0.03, "loudness %.3f, peak %.2f", loud(), peak); std::printf("INFO longest block %.2f ms of 2.9\n", worst * 1000); save(out + "/e_play" + w + ".ppm"); scr_status(st, sizeof st); std::printf("INFO %s\n", st);
    { const int told = g_renamed; run(1); CHECK(named(1, "Sled") && named(5, "Style") && g_renamed == told, "Beat Belt: names, nothing told while it plays"); }
    e->setParameter(e, kLvMusic, 0); run(3); e->setParameter(e, kLvRun, 0); run(7.0); fresh(); run(0.4); CHECK(loud() < 0.002, "pause: silent (%.5f)", loud()); e->setParameter(e, kLvMusic, 1); pad(52, true); run(0.2); CHECK(v.live_.running_ && v.live_.belt_.g.pads > 10, "a pad goes on with the same game");
    // the other way: two pads of the player's choice
    auto calm = [&] { for (int& h : v.live_.belt_.g.height) h = 0; v.live_.belt_.g.misses = 0; };      // chance must not end the game here
    { calm(); e->setParameter(e, kLvControl, 1); run(0.1); const int came = v.live_.belt_.g.pads; CHECK(!v.live_.running_ && v.live_.learn_ == 1 && v.getBool(kLvLearn), "PADS: the game waits and asks for the left one"); save(out + "/e_left" + w + ".ppm");
      pad(60, true); pad(60, false); run(0.05); CHECK(v.live_.learn_ == 2, "then for the right one"); pad(64, true); pad(64, false); run(0.1); CHECK(v.live_.running_ && v.getInt(kLvBeltL) == 61 && v.getInt(kLvBeltR) == 65 && v.live_.belt_.g.pads >= came && came > 5, "both known, the same game goes on");
      calm(); v.live_.belt_.g.sled = 3; pad(64, true); run(0.05); pad(64, false); run(0.3); CHECK(v.live_.belt_.g.sled == 4, "one hit = one place to the right (%d)", v.live_.belt_.g.sled); pad(60, true); run(0.05); pad(60, false); pad(60, true); run(0.05); pad(60, false); run(0.3); CHECK(v.live_.belt_.g.sled == 2, "two hits = two places to the left (%d)", v.live_.belt_.g.sled);
      pad(64, true); run(0.8); CHECK(v.live_.belt_.g.sled == 6, "held: it goes on to the end (%d)", v.live_.belt_.g.sled); pad(64, false); e->setParameter(e, kKnob0, 0.1f); run(0.7); CHECK(v.live_.belt_.g.sled == 6, "the Q-Link does nothing now (%d)", v.live_.belt_.g.sled);
      fresh(); belt::Play copy; belt::Robot br; int last = 0; const int missed = v.live_.belt_.g.misses, lay = v.live_.belt_.g.pads; calm(); play = [&] { if (n % 34 == 0 && last) { pad(last, false); last = 0; } if (n % 34 != 17) return; copy.g = v.live_.belt_.g; copy.running = true; br.seen = -1; br.step(copy); const int d = copy.g.sled - v.live_.belt_.g.sled; if (d && v.live_.belt_.g.colour) { last = d < 0 ? 60 : 64; pad(last, true); } }; run(12); play = nullptr; if (last) pad(last, false); (void)missed;
      CHECK(v.live_.belt_.g.pads - lay > 5 && v.live_.belt_.g.misses <= 1, "played with ten hits a second: %d pads, %d missed, score %d", v.live_.belt_.g.pads - lay, v.live_.belt_.g.misses, v.live_.belt_.g.score);
      calm(); e->setParameter(e, kLvControl, 0.5f); run(0.1); const int at = v.live_.belt_.g.sled; run(0.6); CHECK(v.live_.running_ && v.live_.belt_.g.sled == at && v.getInt(kLvControl) == 1, "back to the Q-Link: the sled stays where it is (%d)", v.live_.belt_.g.sled);
      e->setParameter(e, kLvControl, 1); run(0.1); CHECK(v.live_.running_ && !v.live_.learn_, "pads again: nothing is asked any more"); pad(90, true); pad(91, true); pad(92, true); run(0.05); CHECK(v.live_.learn_ == 1 && !v.live_.running_, "three strange pads: it asks again"); pad(70, true); run(0.02); pad(72, true); run(0.1); CHECK(v.live_.running_ && v.getInt(kLvBeltR) == 73, "new pads, the game goes on");
      e->setParameter(e, kLvControl, 0.5f); run(0.1); }
    play = [&] { v.live_.belt_.g.sled = v.live_.belt_.g.lane > 1 ? 0 : 6; e->setParameter(e, kLvLeft, v.live_.belt_.g.lane > 1 ? 0.0f : 1.0f); }; for (int i = 0; i < 60 && v.live_.running_; ++i) run(0.5); play = nullptr; CHECK(v.live_.over_ && !v.getBool(kLvRun), "pads that nobody catches end the game"); run(0.3); save(out + "/e_over" + w + ".ppm");

    // how loud the games are at the same volume, against Coast Run
    if (way == 0 && !g_strip) { e->setParameter(e, kPage, 3 / (float)(kNumPages - 1)); run(0.5); e->setParameter(e, kRaRun, 1); pad(40, true); run(3); fresh(); run(5); std::printf("INFO Coast Run: loudness %.3f, peak %.2f\n", loud(), peak); pad(40, false); CHECK(v.getInt(kLvBest0 + kBelt) > 0 && v.getInt(kLvBest0 + kPin) > 0 && v.getInt(kLvBest0 + kBreak) > 0 && v.getInt(kLvBest0 + kAstro) > 0, "best scores: %d %d %d %d %d", v.getInt(kLvBest0), v.getInt(kLvBest0 + 1), v.getInt(kLvBest0 + 2), v.getInt(kLvBest0 + 3), v.getInt(kLvBest0 + 4)); }
    { void* ch; const int was = v.getInt(kLvBest0 + kPin); const VstIntPtr sz = e->dispatcher(e, effGetChunk, 0, 0, &ch, 0); std::vector<char> state((char*)ch, (char*)ch + sz); e->dispatcher(e, effSetChunk, 0, sz, state.data(), 0); run(0.5); CHECK(!v.live_.running_ && was > 0 && v.getInt(kLvBest0 + kPin) == was && v.getInt(kLvBeltR) == 73, "a saved project: stopped, best score %d and pads kept", was); }
    choose(4); run(0.5); save(out + "/z_last" + w + ".ppm");

    CHECK(bad == 0, "no broken samples"); CHECK(changed(g_fb.data(), true, false) == 0, "still nothing beside the canvas");
    open(false); run(0.5); CHECK(changed(g_fb.data(), false, true) == 0 && (way == 0 || changed(g_src, false, true) == 0), "another page: nothing is drawn"); open(true); run(0.5); CHECK(changed(g_fb.data(), true, true) > 300000, "back again: the picture is there");
    e->dispatcher(e, effClose, 0, 0, nullptr, 0); open(true); waitMs(200); CHECK(changed(g_fb.data(), true, true) == 0, "plugin removed: nothing is drawn any more");
    std::printf("%d failures\n", fails); return fails;
}
