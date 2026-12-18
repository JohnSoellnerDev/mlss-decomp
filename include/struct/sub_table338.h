#ifndef GUARD_STRUCT_SUB_TABLE338_H
#define GUARD_STRUCT_SUB_TABLE338_H

#include "global.h"

struct SubTable338
{
    u8 filler0[0x38 - 0x0];
    s16 off38;
    u8 filler3A[0x3C - 0x3A];
    void (*func3C)(void *, u32);
};

#endif // GUARD_STRUCT_SUB_TABLE338_H
