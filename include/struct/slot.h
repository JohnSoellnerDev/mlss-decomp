#ifndef GUARD_STRUCT_SLOT_H
#define GUARD_STRUCT_SLOT_H

#include "global.h"

struct Slot
{
    u8 *obj;
    u8 filler4[0x10 - 0x4];
    u32 unk10;
    s32 xFix;
    s32 yFix;
    u8 filler1C[0x3A - 0x1C];
    u16 moveSpeed;
    u8 flag0 : 1;
    u8 flagsRest : 7;
    u8 unk3D;
    u8 filler3E[0x7E - 0x3E];
    u8 flags7E; /* bits 1-2: lock bits (both set: scripts can't change its fields) */
    u8 unk7F : 7;
    u8 flag7F7 : 1;
    u8 flag80 : 1;
    u8 unk80 : 7;
    u8 filler81[0xA4 - 0x81];
    u32 unkA4;
    u32 unkA8;
    u32 unkAC;
    u8 fillerB0[0xC6 - 0xB0];
    s16 unkC6;
    u8 fillerC8[0xD8 - 0xC8];
    u32 unkD8;
    u32 unkDC;
    u32 unkE0;
    u8 fillerE4[0xEC - 0xE4];
    s16 keyEC;
    u8 fillerEE[0xF0 - 0xEE];
    struct PartTemplate *recF0;
    u8 fillerF4[0xF6 - 0xF4];
    s16 unkF6;
    s16 unkF8;
    u8 fillerFA[0xFC - 0xFA];
    s16 unkFC;
    u8 fillerFE[0x102 - 0xFE];
    s16 unk102;
    s16 unk104;
    s16 unk106;
    s16 unk108;
    u8 filler10A[0x10E - 0x10A];
    u16 unk10E;
    u8 flag110;
    u8 status111; /* bit 1: busy this frame */
    u8 filler112[0x11E - 0x112];
    u16 unk11E;
};

#endif // GUARD_STRUCT_SLOT_H
