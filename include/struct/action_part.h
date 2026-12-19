#ifndef GUARD_STRUCT_ACTION_PART_H
#define GUARD_STRUCT_ACTION_PART_H

#include "global.h"
#include "struct/layout_offsets.h"

struct Actor;

struct ActionPart
{
    u8 filler0[0x14 - 0x0];
    struct LayoutOffsets offs;
    u8 filler24[0x38 - 0x24];
    struct Actor *unk38;
    u8 filler3C[0x7D - 0x3C];
    u8 unk7D;
    u8 filler7E[0xD8 - 0x7E];
    s32 targetX;
    s32 targetY;
    s32 targetZ;
    u8 fillerE4[0xEC - 0xE4];
    s16 kind;
    u8 fillerEE[0xF6 - 0xEE];
    s16 hp; /* 0 knocks it out */
    u8 fillerF8[0x102 - 0xF8];
    s16 attack;
    s16 defense;
    u8 filler106[0x10A - 0x106];
    u16 attackScale; /* 8.8 */
    u16 defenseScale; /* 8.8 */
    u8 filler10E[0x113 - 0x10E];
    u8 animFlag113;
    u8 filler114[0x11E - 0x114];
    u16 flags11E;
    u8 filler120;
    u8 bits121_lo : 4;
    u8 bits121_mid : 3;
    u8 bits121_hi : 1;
    u8 filler122[0x124 - 0x122];
    u16 damageScale; /* 8.8, used once by attach_marker_to_part */
    u8 filler126[0x12B - 0x126];
    u8 unk12B; /* 1: damage x1.75 in action_factor's 0x10 path */
};

#endif // GUARD_STRUCT_ACTION_PART_H
