#ifndef GUARD_STRUCT_ACTOR_DATA_H
#define GUARD_STRUCT_ACTOR_DATA_H

#include "global.h"

struct ActorData
{
    u8 filler0[0x18 - 0x0];
    s32 x; /* 8.8 fixed point */
    s32 y;
    s32 z;
    u8 filler24[0x38 - 0x24];
    struct ActorBody *members;
    u8 filler3C[0x44 - 0x3C];
    s32 unk44;
    u8 filler48[0x7E - 0x48];
    u8 mode7E;
    u8 filler7F[0xB0 - 0x7F];
    s32 childCount;
    u8 fillerB4[0xD8 - 0xB4];
    s32 targetX;
    s32 targetY;
    s32 ground; /* the floor's height: a falling actor lands here */
    u8 fillerE4[0xEC - 0xE4];
    s16 partner; /* -1: first of the pair (the second follows it), -2: second, 0: not there */
    u8 fillerEE[0xF6 - 0xEE];
    s16 effect;
    u8 fillerF8[0x111 - 0xF8];
    u8 unk111_0 : 2;
    u8 lock : 1;
    u8 unk111_3 : 5;
    u8 filler112;
    u8 heldItem; /* bit 7: holds an item, bits 0-6: its gItemTable index (0xFF: none) */
    u32 slotValue; /* the gParty value (u16) copied in by the hero's setup, read by the slot's entry */
    u8 filler118[0x11E - 0x118];
    u16 modeBits;
    u8 filler120[0x130 - 0x120];
};

#endif // GUARD_STRUCT_ACTOR_DATA_H
