#ifndef GUARD_STRUCT_SCENE_BITS20_A_H
#define GUARD_STRUCT_SCENE_BITS20_A_H

#include "global.h"

struct SceneBits20A
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 hi2 : 2;
    u8 b7 : 1;
    u8 filler1[0x20A - 0x1];
    u16 lo7 : 7;
    u16 mode : 2;
    u16 hi7 : 7;
};

#endif // GUARD_STRUCT_SCENE_BITS20_A_H
