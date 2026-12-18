#ifndef GUARD_STRUCT_FALL_RECORD_H
#define GUARD_STRUCT_FALL_RECORD_H

#include "global.h"

struct FallRecord
{
    u8 filler0[0x4 - 0x0];
    u16 unk4;
    u16 unk6;
    u8 filler8[0xC - 0x8];
    u16 unkC;
    u8 fillerE[0x34 - 0xE];
    u32 model;
};

#endif // GUARD_STRUCT_FALL_RECORD_H
