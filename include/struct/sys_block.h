#ifndef GUARD_STRUCT_SYS_BLOCK_H
#define GUARD_STRUCT_SYS_BLOCK_H

#include "global.h"

/* The start of gSys: unk2 holds one bit per palette row still to upload. */
struct SysBlock
{
    u16 unk0;
    u16 unk2;
    u8 filler4[0x28 - 0x4];
    u16 keys28;
    u16 keys2A;
    u8 filler2C[0x880 - 0x2C];
    void *oamCur880;
    s32 unk884;
    u8 flags888;
    u8 filler889;
    u8 flags88A;
    u8 filler88B;
};

#endif // GUARD_STRUCT_SYS_BLOCK_H
