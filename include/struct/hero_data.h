#ifndef GUARD_STRUCT_HERO_DATA_H
#define GUARD_STRUCT_HERO_DATA_H

#include "global.h"

struct HeroData
{
    struct ActorPart *first;
    u8 filler4[0xD8 - 0x4];
    s32 targetX; /* home position (where place_part_in_slot put it), 1/256 pixels; drop_to_focus: the x it
                    flies back in to and stops at */
    s32 targetY; /* drop_to_focus: the y it flies back in at */
    s32 targetH;
    struct HeroExt *ext;
    u8 fillerE8[0xEC - 0xE8];
    s16 poseIndex;
    u8 fillerEE[0xF0 - 0xEE];
    struct HeroEffectDesc *effect;
    u8 count;
    u8 fillerF5;
    s16 unkF6; /* HP */
    s16 cursorY; /* max HP */
    u8 fillerFA[0xFC - 0xFA];
    s16 cursorX2; /* SP */
    s16 cursorY2; /* max SP */
    u8 filler100[0x106 - 0x100];
    s16 unk106;
    s16 unk108;
    u8 filler10A[0x110 - 0x10A];
    u8 unk110 : 5;
    u8 unk110_5 : 3;
    u8 flags111; /* bit 1: damage that would defeat it doesn't (see script/slot_cmds.c) */
    u8 filler112[0x114 - 0x112];
    u32 poseValue;
    u8 filler118[0x11E - 0x118];
    u16 flags11E;
    u8 filler120[0x122 - 0x120];
    s16 dropState; /* bits 7-8: the drop roll is done */
};

#endif // GUARD_STRUCT_HERO_DATA_H
