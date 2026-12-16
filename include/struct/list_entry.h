#ifndef GUARD_STRUCT_LIST_ENTRY_H
#define GUARD_STRUCT_LIST_ENTRY_H

#include "global.h"

struct ListEntry
{
    u16 unk0;
    u16 unk2;
    void *block;
    u8 filler8[0xC - 0x8];
    u8 id;
    u8 fillerD[0xF - 0xD];
    u8 active;
    u8 filler10[0x2A - 0x10];
    u16 value; /* +0x2A: the stat hero setups copy into data->slotValue */
    u16 value2; /* +0x2C: the stat jump-orbit setups copy into data->slotValue */
};

#endif // GUARD_STRUCT_LIST_ENTRY_H
