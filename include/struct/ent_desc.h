#ifndef GUARD_STRUCT_ENT_DESC_H
#define GUARD_STRUCT_ENT_DESC_H

#include "global.h"

struct EntDesc
{
    s16 viewOff;
    u8 filler2[0x4 - 0x2];
    void (*cb)(void *, void *, u32, u32);
};

#endif // GUARD_STRUCT_ENT_DESC_H
