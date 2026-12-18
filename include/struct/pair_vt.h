#ifndef GUARD_STRUCT_PAIR_VT_H
#define GUARD_STRUCT_PAIR_VT_H

#include "global.h"

/* Method slot 7 of a part's class table (part->vt): the callee gets the part plus thisOff. */
struct PairVt
{
    u8 filler0[0x38 - 0x0];
    s16 thisOff38;
    u8 filler3A[0x3C - 0x3A];
    void (*fn3C)(void *, s32);
    u8 filler40[0x68 - 0x40];
    s16 thisOff68;
    u8 filler6A[0x6C - 0x6A];
    u8 (*fn6C)(void *);
};

#endif // GUARD_STRUCT_PAIR_VT_H
