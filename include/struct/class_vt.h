#ifndef GUARD_STRUCT_CLASS_VT_H
#define GUARD_STRUCT_CLASS_VT_H

#include "global.h"

struct ClassVt
{
    u8 filler0[0x8 - 0x0];
    s16 thisOffset;
    u8 fillerA[0xC - 0xA];
    void (*fn0C)(void *, u32);
};

#endif // GUARD_STRUCT_CLASS_VT_H
