#ifndef GUARD_STRUCT_SLOT_REC_H
#define GUARD_STRUCT_SLOT_REC_H

#include "global.h"
#include "struct/slot_rect_u.h"

// Slot record (0x4C-byte stride): the slot rectangle sits at +0x34, as in the state's slots.
struct SlotRec
{
    u8 filler0[0x8 - 0x0];
    u32 unk8;
    u8 unkC;
    u8 unkD;
    u8 fillerE[0x12 - 0xE];
    u8 flags12; /* struct SlotRecFlags12 */
    u8 filler13[0x2C - 0x13];
    u32 unk2C;
    u8 filler30[0x34 - 0x30];
    struct SlotRectU rect;
};

#endif // GUARD_STRUCT_SLOT_REC_H
