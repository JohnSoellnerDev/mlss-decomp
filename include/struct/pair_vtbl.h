#ifndef GUARD_STRUCT_PAIR_VTBL_H
#define GUARD_STRUCT_PAIR_VTBL_H

#include "global.h"
#include "struct/vt_slot.h"

/* The routine table of a sub object: +0x68 is the per-frame routine and the offset of its argument. */
struct PairVtbl
{
    u8 filler0[0x38 - 0x0];
    struct VtSlot step38;
    u8 filler40[0x68 - 0x40];
    struct VtSlot step68;
};

#endif // GUARD_STRUCT_PAIR_VTBL_H
