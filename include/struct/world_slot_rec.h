#ifndef GUARD_STRUCT_WORLD_SLOT_REC_H
#define GUARD_STRUCT_WORLD_SLOT_REC_H

#include "global.h"

// The record WorldState.unk2D8 points to.
struct WorldSlotRec
{
    u16 unk0;
    u8 unk2;
    s8 unk3; /* owner_wait_entry: > 0 a slot target level, -1 the default (0xA) */
    u8 unk4;
    u8 unk5_lo : 2;
    u8 unk5_2 : 2;
    u8 unk5_4 : 1;
    u8 unk5_hi : 3;
    u16 unk6;
    u8 filler8[0xA - 0x8];
    u16 unkA; /* cleared by state_prepare_world */
};

#endif // GUARD_STRUCT_WORLD_SLOT_REC_H
