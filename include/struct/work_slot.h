#ifndef GUARD_STRUCT_WORK_SLOT_H
#define GUARD_STRUCT_WORK_SLOT_H

#include "global.h"

/* The Entry of slot idx: slots 0-7 keep it at +8 of gWorld->slots[idx], slots 8-15 in an
 * array of 0xD0-byte records at gWorkBuf + 0x980. */
struct WorkSlot
{
    u8 data[208];
};

#endif // GUARD_STRUCT_WORK_SLOT_H
