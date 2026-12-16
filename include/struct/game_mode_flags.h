#ifndef GUARD_STRUCT_GAME_MODE_FLAGS_H
#define GUARD_STRUCT_GAME_MODE_FLAGS_H

#include "global.h"

struct GameModeFlags
{
    u32 mode : 5;
    u16 bit5 : 1;
    u32 bit6 : 1;
    u16 sub7 : 3;
    u32 sub10 : 5;
    u16 bit15 : 1;
    u8 filler2[0x4 - 0x2];
};

#endif // GUARD_STRUCT_GAME_MODE_FLAGS_H
