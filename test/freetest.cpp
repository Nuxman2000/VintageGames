// An MPC that lets its own picture buffer go while the plugin draws (a page change, a menu). The plugin must survive it.
// Windows only. MPC's mapping is real memory that is really given back; a second mapping of the same buffer stays valid, as on Linux.
//   zig c++ -std=c++17 -O2 -DSCREENDRAW_TEST -Itest/fake -I../../framework -Isrc -o freetest.exe test/freetest.cpp -lwinmm
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define NOMINMAX
#include <windows.h>
#include <timeapi.h>
#undef near
#undef far

static constexpr int LW = 1280, LH = 800, CX = 17, CY = 173, CW = 986, CH = 460; static constexpr size_t LEN = (size_t)LW * LH * 4;
static std::vector<uint32_t> g_fb; static HANDLE g_buf; static std::atomic<uint32_t*> g_mpc{ nullptr };
static char* const kPlace = (char*)0x30000000;                                     // below 4 GB: "unsigned long" is short on Windows
static std::FILE* fakeOpen(const char* p, const char* m)
{
    if (std::strcmp(p, "/proc/self/maps")) return std::fopen(p, m);
    std::FILE* f = std::fopen("maps.txt", "wb"); if (f) { if (uint32_t* b = g_mpc.load()) std::fprintf(f, "%lx-%lx rw-s 100000 00:06 77 /dev/dri/card0\n", (unsigned long)(uintptr_t)b, (unsigned long)((uintptr_t)b + LEN)); std::fclose(f); }
    return std::fopen("maps.txt", "rb");
}
static void* fakeMap() { return g_fb.data(); }
#define TEST_OWN_MAPS 1
static void* secondMap() { return g_mpc.load() ? MapViewOfFile(g_buf, FILE_MAP_ALL_ACCESS, 0, 0, LEN) : (void*)-1; }
static void dropMap(void* p) { if (p != g_fb.data()) UnmapViewOfFile(p); }
#define fopen fakeOpen
#include "../src/screendraw.cpp"
#undef fopen
#include "../src/road_screen.h"

static void page(uint32_t* b)
{
    for (int y = 0; y < LH; ++y) for (int x = 0; x < LW; ++x) b[y * LW + x] = 0xff202020;
    for (int x = 0; x < CW; ++x) for (int y = 0; y < CH; ++y)
    {
        uint32_t c = y == 0 || y == CH - 1 ? SCR_CANVAS_LINE : SCR_CANVAS_BG; if (x == 0) c = y & 1 ? SCR_MARK_L_B : SCR_MARK_L_A; if (x == CW - 1) c = y & 1 ? SCR_MARK_R_B : SCR_MARK_R_A;
        b[(CY + y) * LW + CX + x] = 0xff000000u | c;
    }
}
static LONG WINAPI fault(EXCEPTION_POINTERS* e)
{
    const uintptr_t a = e->ExceptionRecord->NumberParameters > 1 ? e->ExceptionRecord->ExceptionInformation[1] : 0; const bool in = a >= (uintptr_t)kPlace && a < (uintptr_t)kPlace + LEN;
    std::printf("  CRASH 0x%lx at address %p: %s\n", e->ExceptionRecord->ExceptionCode, (void*)a, in ? "inside the buffer MPC has just let go" : "somewhere else"); ExitProcess(3);
}
static road::Screen g_road; static racer::Game g_game; static int g_painted = 0;
static int paint(void*, scr_canvas_t* c) { g_game.distance += 1.3; g_road.post(g_game, 0, true); ++g_painted; return g_road.paint(*c); }

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0); timeBeginPeriod(1); SetUnhandledExceptionFilter(fault);
    g_game.newGame(); g_game.state = racer::State::Drive; g_game.speed = 40;
    std::FILE* f = std::fopen("fb.bin", "wb"); if (f) std::fclose(f); _putenv("SCREENDRAW_FAKE_FB=fb.bin,1280,800");
    g_fb.assign(LEN / 4, 0); page(g_fb.data());                                    // on screen, never changed by MPC: the plugin draws into both
    scr_set_fps(60); int turns = 0, reached = 0; const auto t0 = std::chrono::steady_clock::now();
    while (std::chrono::steady_clock::now() - t0 < std::chrono::seconds(25))
    {
        g_buf = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, (DWORD)LEN, nullptr);
        uint32_t* b = (uint32_t*)MapViewOfFileEx(g_buf, FILE_MAP_ALL_ACCESS, 0, 0, LEN, kPlace); if (!b) { std::printf("  no memory at the wanted place\n"); return 2; }
        page(b); g_mpc = b; scr_attach(&g_road, &paint); std::this_thread::sleep_for(std::chrono::microseconds(450000 + turns * 1370 % 17000));
        int drawn = 0; for (int x = 40; x < 980; x += 7) drawn += (b[(CY + 400) * LW + x] & 0xffffff) != SCR_CANVAS_BG; reached += drawn > 20;
        g_mpc = nullptr; UnmapViewOfFile(b); CloseHandle(g_buf); ++turns; std::this_thread::sleep_for(std::chrono::milliseconds(15)); scr_detach(&g_road); page(g_fb.data());
    }
    std::printf("  buffer let go %d times, picture had reached it %d times, %d pictures drawn, no crash\n", turns, reached, g_painted);
    std::printf(reached > turns / 2 && g_painted > 300 ? "all passed\n" : "FAILED: the drawing did not work\n"); return !(reached > turns / 2 && g_painted > 300);
}
