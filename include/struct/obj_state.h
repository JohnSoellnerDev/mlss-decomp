#ifndef GUARD_STRUCT_OBJ_STATE_H
#define GUARD_STRUCT_OBJ_STATE_H

#include "global.h"
#include "struct/slot_rect.h"

struct ObjState
{
    u8 filler0[0x34 - 0x0];
    struct SlotRect slots[4];
    u8 filler164[0x184 - 0x164];
    u8 *map;
    u16 *header;
    u16 *hofs;
    u16 *vofs;
    u32 unk194;
    u16 prevX;
    u16 prevY;
    u16 wallX;
    u16 wallY;
    u16 velX;
    u16 velY;
    u16 posX;
    u16 posY;
    s16 boxX0;
    s16 boxY0;
    s16 boxX1;
    s16 boxY1;
    u8 filler1B0[0x1B2 - 0x1B0];
    u8 slotMask;
    u8 unk1B3;
    u8 unk1B4;
    u8 filler1B5[0x1B8 - 0x1B5];
    u8 flags;
    u8 filler1B9[0x1BC - 0x1B9];
};

#endif // GUARD_STRUCT_OBJ_STATE_H
