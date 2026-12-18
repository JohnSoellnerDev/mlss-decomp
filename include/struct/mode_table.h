#ifndef GUARD_STRUCT_MODE_TABLE_H
#define GUARD_STRUCT_MODE_TABLE_H

#include "global.h"

struct ModeTable
{
    u8 filler0[0x30 - 0x0];
    s16 off30;
    u8 filler32[0x34 - 0x32];
    void (*fn34)(void *);
    s16 off38;
    u8 filler3A[0x3C - 0x3A];
    void (*fn3C)(void *);
};

#endif // GUARD_STRUCT_MODE_TABLE_H
