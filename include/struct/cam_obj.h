#ifndef GUARD_STRUCT_CAM_OBJ_H
#define GUARD_STRUCT_CAM_OBJ_H

#include "global.h"

/* The transition scene's camera: scroll, pan offset, wobble and the hblank window. */
struct CamObj
{
    u8 filler0[0x500];
    s32 unk500; /* scroll X: -(target X + offset X), 8.8 fixed point */
    s32 unk504; /* scroll Y */
    s32 unk508; /* offset X from the followed point, 8.8 (the keys pan it) */
    s32 unk50C; /* offset Y */
    s16 unk510; /* wobble: added to offset X every wobble frame */
    u8 filler512[2];
    u16 unk514; /* wobble: offset Y step this frame (3/64 of the cosine) */
    u8 filler516[2];
    u16 unk518; /* wobble phase, +12 a frame from 1 until it passes 0xFF; 0: no wobble */
    u8 filler51A[2];
    s16 unk51C; /* copy of the wobble step */
    u8 filler51E[2];
    u16 unk520;
    u8 filler522[2];
    void *unk524;
    /* bit 0: the hblank handlers take BG2's scroll (and the blend) per line from gHblankTablePtr */
    s16 unk528;
    u8 filler52A[2];
    s32 unk52C; /* zoom factor, set by cam_set_factor */
    s32 unk530; /* window radius, scaled by the factor for the range test and the line table */
    s32 unk534; /* radius the window grows to when bit 2 (unk528) is set */
    s32 unk538; /* radius step per frame while growing */
    s32 unk53C;
};

#endif // GUARD_STRUCT_CAM_OBJ_H
