#ifndef GUARD_STRUCT_SLOT_POS_H
#define GUARD_STRUCT_SLOT_POS_H

#include "global.h"

struct SlotPos
{
    u16 x;
    u16 y;
    u8 filler4[0xE - 0x4];
    u16 depth; /* 0x7FFF - y: lower sprites draw in front */
};

#endif // GUARD_STRUCT_SLOT_POS_H
