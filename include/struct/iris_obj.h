#ifndef GUARD_STRUCT_IRIS_OBJ_H
#define GUARD_STRUCT_IRIS_OBJ_H

#include "global.h"
#include "struct/vec2.h"

struct Sprite;

enum IrisFlags
{
    IRIS_FLAG_ON = 1,
    IRIS_FLAG_GROWING = 4,   /* scale grows towards targetScale (obj_set_value_steps) */
    IRIS_FLAG_CHANGING = 8,  /* the scale changes: it grows, or else shrinks */
    IRIS_FLAG_NO_WOBBLE = 0x20,
};

/* The circle of light around hero A in the second transition scene: a window whose edges are set per
 * scanline (hblank_iris_window). 24.8 fixed point. */
struct IrisObj
{
    u16 *rows;          /* REG_WIN0H for each scanline */
    struct Vec2 scroll; /* minus the centre */
    struct Vec2 offset; /* the centre, from the hero */
    s16 wobbleX;        /* added to the offset each frame of the wobble */
    u8 filler16[2];
    u16 wobbleY;
    u8 filler1A[2];
    u16 wobblePhase; /* gCosineTable index, +12 a frame from 1 until it passes 0xFF; 0: no wobble */
    u8 filler1E[2];
    u16 unk20;
    u8 filler22[2];
    u16 unk24;
    u8 filler26[2];
    struct Sprite *sprite;
    u16 flags; /* enum IrisFlags */
    u8 filler2E[2];
    s32 radius; /* pixels */
    s32 scale;  /* 16.16: the part of the radius that counts as lit (obj_point_in_iris) */
    s32 targetScale;
    s32 scaleStep;
    s32 unk40;
};

#endif // GUARD_STRUCT_IRIS_OBJ_H
