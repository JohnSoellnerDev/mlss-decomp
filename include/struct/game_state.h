#ifndef GUARD_STRUCT_GAME_STATE_H
#define GUARD_STRUCT_GAME_STATE_H

#include "global.h"

struct GameState
{
    u8 filler0[0x1C - 0x0];
    u8 tileBufs[3][2084];
    s32 bg1OffsetX;
    s32 bg1OffsetY;
    s32 bg3OffsetX;
    s32 bg3OffsetY;
    void *objects[256];
    struct Char *charA;
    struct Char *charB;
    void *unk1CA0;
    void *unk1CA4;
    void *window;
    void *unk1CAC;
    void *mainObj;
    struct CamTarget *camTarget;
    s32 camX;
    s32 camY;
    u8 filler1CC0[0x1CC4 - 0x1CC0];
    u16 flags;
    u8 filler1CC6[0x1CC8 - 0x1CC6];
    s16 waveAmp;
    u8 filler1CCA[0x1F12 - 0x1CCA];
    s16 speed;
    u8 filler1F14[0x1F1C - 0x1F14];
    u16 unk1F1C; /* initial jump speed of the walker (StateObj), 500 */
    u8 filler1F1E[0x1F20 - 0x1F1E];
    u8 unk1F20;
    u8 filler1F21[0x1F24 - 0x1F21];
};

#endif // GUARD_STRUCT_GAME_STATE_H
