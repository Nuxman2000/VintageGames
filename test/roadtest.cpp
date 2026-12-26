// The live picture of Coast Run: the whole plugin with the real drawing thread, against a piece of memory that stands for the MPC's screen.
//   roadtest start OUT.ppm          the picture of the start for art/road_start.png
//   roadtest PAGE.rgb OUTDIR [0-3]  only one way to the screen, so that four can run side by side, each with its own OUTDIR. PAGE.rgb: the page as the MPC shows it, 1280 x 628, 3 bytes a pixel (test/road_page.py)
// Compile with -DSCREENDRAW_TEST -Itest/fake; the folder fake/ stands in for a few Linux headers.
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

static std::vector<uint32_t> g_fb;       // the "screen"
static uint32_t* g_src = nullptr;        // the MPC's own buffer (below 4 GB, because long has 32 bits here)
static std::string g_maps;               // stands for /proc/self/maps
static std::FILE* fakeOpen(const char* p, const char* m) { return std::fopen(std::strcmp(p, "/proc/self/maps") ? p : g_maps.c_str(), m); }
static void* fakeMap() { return g_fb.data(); }
#define TEST_OWN_MAPS 1
static void* secondMap() { return g_src; }
static void dropMap(void*) {}
#define fopen fakeOpen
#include "../src/screendraw.cpp"
#undef fopen
#undef near
#include "mpc_plugin.h"
#define private public
#include "VintageGames.cpp"
#undef private

static constexpr int LW = 1280, LH = 800, TOP = 110, CX = 18, CY = 64 + TOP, CW = 984, CH = 458;
static bool g_portrait = true;
static std::vector<uint8_t> g_page;
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); if (!ok_) ++fails; std::printf("%s ", ok_ ? "PASS" : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static size_t at(int x, int y) { return g_portrait ? (size_t)((LW - 1 - x) * LH + y) : (size_t)(y * LW + x); }
static uint32_t page(int x, int y)
{
    if (y < TOP || y >= TOP + 628) return 0xff202020u;
    const uint8_t* p = &g_page[(size_t)((y - TOP) * LW + x) * 3];
    return 0xff000000u | (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
}
static void show(uint32_t* to, bool coast) { for (int x = 0; x < LW; ++x) for (int y = 0; y < LH; ++y) to[at(x, y)] = coast ? page(x, y) : 0xff334455u; }
static int changed(const uint32_t* in, bool coast, bool all)          // pixels that differ from the page, outside the road only or everywhere
{
    int n = 0;
    for (int x = 0; x < LW; ++x) for (int y = 0; y < LH; ++y)
        if ((all || x < CX || x >= CX + CW || y < CY || y >= CY + CH) && in[at(x, y)] != (coast ? page(x, y) : 0xff334455u)) ++n;
    return n;
}
static void waitMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
static void save(const std::string& name, const uint32_t* from)
{
    std::FILE* f = std::fopen(name.c_str(), "wb"); if (!f) return;
    std::fprintf(f, "P6 %d %d 255\n", LW, 628);
    for (int y = TOP; y < TOP + 628; ++y) for (int x = 0; x < LW; ++x) { const uint32_t v = from[at(x, y)]; std::fputc(v >> 16 & 255, f); std::fputc(v >> 8 & 255, f); std::fputc(v & 255, f); }
    std::fclose(f);
}
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }

static int startPicture(const char* name)
{
    auto s = std::make_unique<road::Screen>(); racer::Game g; s->post(g, 0, false);
    std::vector<uint32_t> px((size_t)CW * CH); scr_canvas_t c{}; c.w = CW; c.h = CH; c.px = px.data(); if (!s->paint(c)) return 1;
    std::FILE* f = std::fopen(name, "wb"); if (!f) return 1;
    std::fprintf(f, "P6 %d %d 255\n", CW, CH);
    for (int y = 0; y < CH; ++y) for (int x = 0; x < CW; ++x) { const uint32_t v = px[(size_t)x * CH + y]; std::fputc(v >> 16 & 255, f); std::fputc(v >> 8 & 255, f); std::fputc(v & 255, f); }
    std::fclose(f); return 0;
}

int main(int argc, char** argv)
{
    if (argc < 3) return 1;
    if (!std::strcmp(argv[1], "start")) return startPicture(argv[2]);
    const std::string out = argv[2]; const int only = argc > 3 ? std::atoi(argv[3]) : -1;
    if (HMODULE mm = LoadLibraryA("winmm.dll")) if (auto fine = (UINT(WINAPI*)(UINT))(void*)GetProcAddress(mm, "timeBeginPeriod")) fine(1);      // else Windows wakes a thread only every 16 ms
    g_page.resize(1280 * 628 * 3); { std::FILE* f = std::fopen(argv[1], "rb"); if (!f || std::fread(g_page.data(), 1, g_page.size(), f) != g_page.size()) return 1; std::fclose(f); }
    if (std::FILE* f = std::fopen((out + "/fb.bin").c_str(), "wb")) std::fclose(f);
    const size_t bytes = (size_t)LW * LH * 4;
    g_src = (uint32_t*)VirtualAlloc((void*)0x20000000, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    CHECK(g_src != nullptr, "test buffer"); if (!g_src) return 1;

    // the ways an MPC brings its buffer to the screen. The page changes there, as digits, needle and knobs do.
    static const char* kWay[4] = { "only the screen (portrait)", "only the screen (landscape)", "own buffer, shown all the time (One+)", "own buffer, shown only when the page changes (Live III)" };
    for (int way = 0; way < 4; ++way)
    {
        if (only >= 0 && way != only) continue;
        std::printf("--- %s\n", kWay[way]);
        g_portrait = way != 1; g_fb.assign((size_t)LW * LH, 0);
        _putenv(("SCREENDRAW_FAKE_FB=" + out + "/fb.bin," + (g_portrait ? "800,1280" : "1280,800")).c_str());
        g_maps = out + (way < 2 ? "/none.txt" : "/maps.txt");
        if (way >= 2) if (std::FILE* f = std::fopen(g_maps.c_str(), "wb")) { const unsigned a = (unsigned)(uintptr_t)g_src; std::fprintf(f, "%x-%x rw-s 00000000 00:06 1 /dev/dri/card0\n", a, a + (unsigned)bytes); std::fclose(f); }
        S.src_bad = 0;
        AEffect* e = VSTPluginMain(host); auto& v = *(VintageGames*)(mpc::Plugin*)e->object; const int B = 128; std::vector<float> l(B), r(B); float* o[2] = { l.data(), r.data() };
        e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f); e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
        const auto t0 = std::chrono::steady_clock::now(); double done = 0; int torn = 0, looks = 0, still = 0, n = 0; std::vector<uint32_t> before; bool coast = false;
        auto open = [&](bool yes) { pthread_mutex_lock(&S.mtx); coast = yes; show(g_src, yes); if (way < 2) show(g_fb.data(), yes); else std::memcpy(g_fb.data(), g_src, bytes); pthread_mutex_unlock(&S.mtx); };
        auto bring = [&] { pthread_mutex_lock(&S.mtx); std::memcpy(g_fb.data(), g_src, bytes); pthread_mutex_unlock(&S.mtx); };
        // real time: sound in blocks, sometimes the MPC paints; looks at the screen in between
        auto run = [&](double sec, bool look) { const double end = done + sec; while (done < end) { e->processReplacing(e, nullptr, o, B); done += B / 44100.0; ++n;
            const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); if (done > now) waitMs((int)((done - now) * 1000)); else if (now - done > 0.2) done = now;
            if (way == 2 && n % 6 == 0) bring(); if (way == 3 && n % 28 == 0) bring();
            if (look && n % 9 == 0) { pthread_mutex_lock(&S.mtx); std::vector<uint32_t> is; for (int x = CX + 20; x < CX + CW - 20; x += 13) for (int y = CY + 5; y < CY + CH; y += 11) is.push_back(g_fb[at(x, y)]); int same = 0, k = 0;
                for (int x = CX + 20; x < CX + CW - 20; x += 13) for (int y = CY + 5; y < CY + CH; y += 11) same += is[(size_t)k++] == page(x, y); pthread_mutex_unlock(&S.mtx); ++looks; torn += same > k * 6 / 10; still += is == before; before = is; } } };
        run(0.5, false); open(false); run(0.6, false); CHECK(changed(g_fb.data(), false, true) == 0, "start page: nothing is drawn");
        e->setParameter(e, kHelpSeen, 1); e->setParameter(e, kPage, 3 / 7.0f); run(0.05, false); open(true); run(0.8, false);
        char st[200]; scr_status(st, sizeof st); std::printf("INFO %s\n", st);
        CHECK(changed(g_fb.data(), true, false) == 0, "beside the road nothing changes (%d)", changed(g_fb.data(), true, false)); { int rim = 0; for (int i = 0; i < 4; ++i) rim += g_fb[at(CX + i, CY + 3 - i)] == page(CX + i, CY + 3 - i) && g_fb[at(CX + CW - 1 - i, CY + CH - 4 + i)] == page(CX + CW - 1 - i, CY + CH - 4 + i); CHECK(rim == 4, "round corners stay"); }
        if (way < 2) save(out + (way ? "/road_landscape.ppm" : "/road_ready.ppm"), g_fb.data());
        e->setParameter(e, kRaRun, 1); VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof m; m.midiData[0] = (char)0x90; m.midiData[1] = 40; m.midiData[2] = 100; VstEvents ev{}; ev.numEvents = 1; ev.events[0] = (VstEvent*)&m; e->dispatcher(e, effProcessEvents, 0, 0, &ev, 0);
        run(1.0, false); looks = torn = still = 0; run(3.0, true); CHECK(v.ra_.speed > 40, "driving, %.0f km/h", v.ra_.speed * 3.6f); CHECK(torn == 0, "the picture of the skin never shows through (%d of %d looks)", torn, looks); CHECK(still < looks / 3, "the picture moves (%d of %d looks the same)", still, looks);
        scr_status(st, sizeof st); std::printf("INFO %s\n", st); if (!way) save(out + "/road_drive.ppm", g_fb.data());
        CHECK(changed(g_fb.data(), true, false) == 0, "still nothing beside the road");
        e->setParameter(e, kRaRun, 0); run(1.3, false); if (!way) save(out + "/road_pause.ppm", g_fb.data());
        e->setParameter(e, kPage, 0); run(0.05, false); open(false); run(0.5, false); CHECK(changed(g_fb.data(), false, true) == 0 && changed(g_src, false, true) == 0, "back on the start page: nothing is drawn");
        e->setParameter(e, kPage, 3 / 7.0f); open(true); run(0.5, false); CHECK(changed(g_fb.data(), true, true) > 100000, "the page opens again: the road is there");
        e->setParameter(e, kHelp, 1); run(0.1, false); CHECK(S.nowners == 0, "help card open: drawing stops"); e->setParameter(e, kHelp, 0); run(0.2, false); CHECK(S.nowners == 1, "card closed: drawing goes on");
        e->dispatcher(e, effClose, 0, 0, nullptr, 0); open(true); waitMs(200); CHECK(changed(g_fb.data(), true, true) == 0, "plugin removed: nothing is drawn any more");
    }
    std::printf("%d failures\n", fails); return fails;
}
