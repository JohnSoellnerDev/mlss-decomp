#ifndef GUARD_STRUCT_PAIR_VTBL_H
#define GUARD_STRUCT_PAIR_VTBL_H

#include "global.h"
#include "struct/vt_slot.h"
#include "struct/pair_vt_slot.h"

/* The routine table (class) of a sub object (a part of the pair): +0x38 is called with (part + offset, 1),
 * +0x68 is the per-frame routine and the offset of its argument. */
struct PairVtbl
{
    u8 filler0[0x38 - 0x0];
    struct VtSlot step38;
    u8 filler40[0x68 - 0x40];
    struct PairVtSlot step68;
};

#endif // GUARD_STRUCT_PAIR_VTBL_H
