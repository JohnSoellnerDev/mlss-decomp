#ifndef GUARD_STRUCT_SYS_PAL_H
#define GUARD_STRUCT_SYS_PAL_H

#include "global.h"

/* gSys as cmd_slot_copy_tile uses it. */
struct SysPal
{
    u16 objPalDirty; /* OBJ palettes (bit per palette) to upload from gUnk_02000280 */
    u8 filler2[0x880 - 0x2];
    u32 unk880;
    u32 unk884;
    u8 unk888; /* bits 1-2 set: pictures use the next gTileHalfTable entry */
    u8 filler889[0x8C0 - 0x889];
    u8 lang;
    u8 filler8C1[0x8C4 - 0x8C1];
};

#endif // GUARD_STRUCT_SYS_PAL_H
