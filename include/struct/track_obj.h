#ifndef GUARD_STRUCT_TRACK_OBJ_H
#define GUARD_STRUCT_TRACK_OBJ_H

#include "global.h"

struct TrackObj
{
    u8 filler0[0x4 - 0x0];
    u32 unk04;
    u8 filler8[0x14 - 0x8];
    u16 unk14;
    u8 filler16[0x1E - 0x16];
    u16 selector;
    u8 filler20[0x36 - 0x20];
    u16 widthPx[2];
    u8 filler3A[0x3C - 0x3A];
    u16 heightPx[2];
    u8 filler40[0x42 - 0x40];
    u16 mapCols[2];
    u8 filler46[0x48 - 0x46];
    u16 mapRows[2];
    u8 filler4C[0x4E - 0x4C];
    u16 posA[2];
    s16 camX;
    u16 posB[2];
    s16 camY;
    u16 dstA[2];
    s16 velX;
    u16 dstB[2];
    s16 velY;
    s16 stepA[2];
    u16 deltaX;
    s16 stepB[2];
    u16 deltaY;
    u16 baseA[2];
    u8 filler76[0x78 - 0x76];
    u16 baseB[2];
    u8 filler7C[0x7E - 0x7C];
    s16 scaleA[2];
    u8 filler82[0x84 - 0x82];
    s16 scaleB[2];
    u8 filler88[0x8A - 0x88];
    u8 flags[2];
    u8 filler8C;
    u8 phase[2];
    u8 filler8F;
    u8 rate[2];
};

#endif // GUARD_STRUCT_TRACK_OBJ_H
