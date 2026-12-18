#ifndef GUARD_STRUCT_ENT_DESC10_H
#define GUARD_STRUCT_ENT_DESC10_H

#include "global.h"

struct EntDesc10
{
    s16 viewOff;
    u8 filler2[0x4 - 0x2];
    void (*cb)(void *, u32, u32, void *);
};

#endif // GUARD_STRUCT_ENT_DESC10_H
