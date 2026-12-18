#ifndef GUARD_STRUCT_WORLD_SLOT_TABLE_H
#define GUARD_STRUCT_WORLD_SLOT_TABLE_H

#include "global.h"

struct WorldSlotTable
{
    u8 filler0[0x58 - 0x0];
    u8 *slots[8];
};

#endif // GUARD_STRUCT_WORLD_SLOT_TABLE_H
