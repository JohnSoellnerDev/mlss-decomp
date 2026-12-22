#ifndef GUARD_STRUCT_SLOT_TABLE_H
#define GUARD_STRUCT_SLOT_TABLE_H

#include "global.h"

struct SlotTable
{
    u8 *entries;
    u8 filler4[0xC - 0x4];
    struct EnemyAttack *slots; /* actors attached to the record run these slots' routines */
    u8 filler10[0x2C - 0x10];
    u8 *records;
};

#endif // GUARD_STRUCT_SLOT_TABLE_H
