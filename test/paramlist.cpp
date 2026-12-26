// Writes every parameter (id, name, kind, range, default, choices): old and new version must agree, or saved projects break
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
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#define private public
#define protected public
#include "VintageGames.cpp"
static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }
int main()
{
    AEffect* e = VSTPluginMain(host); auto& v = *static_cast<VintageGames*>(static_cast<mpc::Plugin*>(e->object));
    for (int i = 0; i < kNumParams; ++i) { const mpc::Param& p = v.param(i); std::printf("%d|%s|%s|%d|%g|%g|%g|", i, p.id.c_str(), p.name.c_str(), (int)p.kind, p.min, p.max, p.def); for (const auto& c : p.choices) std::printf("%s,", c.c_str()); std::printf("\n"); }
#ifdef OLD
    std::printf("#bo %d %d %d %d %d %d\n", breakout::kBalls, breakout::kCells, breakout::kMaxLives, breakout::kShots, breakout::kNumExtras, breakout::kLevels);
    std::printf("#du %d %d %d\n", duel::kBalls, duel::kNumExtras, duel::kCells); std::printf("#pi %d %d %d %d %d\n", pinball::kBalls, pinball::kLayers, pinball::kMostPoints, (int)kNumPiTexts, (int)kNumPiMessages);
    std::printf("#be %d %d %d %d %d %d %d\n", belt::kLanes, belt::kMost, belt::kColours, belt::kJoker, belt::kWhite, belt::kMayMiss, (int)kNumBeMessages); std::printf("#cells"); for (int c = 0; c < breakout::kCells; ++c) std::printf(" %d", v.bo_.cell[c]); std::printf("\n#duo"); for (int c = 0; c < duel::kCells; ++c) std::printf(" %d", v.du_.cell[c]); std::printf("\n");
#endif
    return 0;
}
