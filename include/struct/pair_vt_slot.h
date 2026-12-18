#ifndef GUARD_STRUCT_PAIR_VT_SLOT_H
#define GUARD_STRUCT_PAIR_VT_SLOT_H

#include "global.h"

/* One routine of a sub object's table: the offset of its argument, then the routine. */
struct PairVtSlot
{
    s16 offset;
    u8 filler2[0x4 - 0x2];
    u8 (*fn)(void *self);
};

#endif // GUARD_STRUCT_PAIR_VT_SLOT_H
