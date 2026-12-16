#ifndef GUARD_STRUCT_EFFECT_H
#define GUARD_STRUCT_EFFECT_H

#include "global.h"

struct Effect
{
    u8 filler0[0x5 - 0x0];
    u8 flags5;
    u8 filler6[0x8 - 0x6];
    u16 unk8;
    u16 unkA;
};

#endif // GUARD_STRUCT_EFFECT_H
