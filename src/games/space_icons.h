// space_icons.h - small pictures for the extras and the display of Astro Slay, 16 x 16 points: more shots, shield, bomb
#pragma once
#include <cstdint>

namespace space {

static const char* const kIcon[3][16] = {
    { "....k......k....", "...kyk....kyk...", "..kywyk..kywyk..", "..kywyk..kywyk..", "..kywyk..kywyk..", "..kywyk..kywyk..", "..kywyk..kywyk..", "..kywyk..kywyk..",
      "..kywyk..kywyk..", "..koyok..koyok..", "..koyok..koyok..", "..koook..koook..", "..koook..koook..", "...kok....kok...", "....k......k....", "................" },
    { "..kkkkkkkkkkkk..", ".kwwwwwwwwwwwwk.", ".kwggggggeeeewk.", ".kwggggggeeeewk.", ".kwggggggeeeewk.", ".kwggggggeeeewk.", ".kwggggggeeeewk.", ".kwggggggeeeewk.",
      ".kwggggggeeeewk.", "..kwgggggeeewk..", "..kwgggggeeewk..", "...kwggggeewk...", "....kwgggewk....", ".....kwggwk.....", "......kwwk......", ".......kk......." },
    { "............y...", "...........ywy..", ".........tt.y...", "........tt......", "....kkkkkk......", "...kppppppk.....", "..kpwwppppdk....", ".kpwwpppppddk...",
      ".kpwppppppddk...", ".kppppppppddk...", ".kppppppppddk...", ".kpppppppdddk...", "..kpppppdddk....", "...kddddddk.....", "....kkkkkk......", "................" } };

static inline uint32_t iconColour(char c)
{
    switch (c) { case 'k': return 0x100C24; case 'w': return 0xFFFFFF; case 'y': return 0xFFE048; case 'o': return 0xFF8A20; case 'g': return 0x58F098; case 'e': return 0x28B46C;
                 case 'p': return 0xFF5080; case 'd': return 0xA82050; default: return 0xD8C8A8; }
}

} // namespace space
