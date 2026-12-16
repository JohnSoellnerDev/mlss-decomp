#ifndef GUARD_STRUCT_VT_SLOT8_H
#define GUARD_STRUCT_VT_SLOT8_H

#include "global.h"

struct VtSlot8
{
    s16 offset;
    u8 filler2[0x4 - 0x2];
    void (*fn)(void *, u32);
};

#endif // GUARD_STRUCT_VT_SLOT8_H
