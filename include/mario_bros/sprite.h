#ifndef GUARD_MARIO_BROS_SPRITE_H
#define GUARD_MARIO_BROS_SPRITE_H

#include "global.h"

/* An entry of OAM. The fourth halfword of every entry is a quarter of an affine matrix. */
struct MbOam
{
    u32 y          : 8;
    u32 affineMode : 2;
    u32 objMode    : 2;
    u32 mosaic     : 1;
    u32 bpp        : 1;
    u32 shape      : 2;
    u32 x          : 9;
    u32 matrixNum  : 3;
    u32 hFlip      : 1;
    u32 vFlip      : 1;
    u32 size       : 2;
    u16 tile       : 10;
    u16 priority   : 2;
    u16 palette    : 4;
    u16 affineParam;
};

extern const struct MbOam gOamEmptyEntry;

/* What mb_sprite_add_affine and the drawing routines in RAM get: one sprite of any size */
struct MbSprite
{
    /* 00 */ s32 x;
    /* 04 */ s32 y;
    /* 08 */ u8 hFlip;
    /* 09 */ u8 vFlip;
    /* 0A */ u8 palette;

    /* 0C */ u16 tile;
    /* 0E */ u8 priority;
    /* 0F */ u8 objMode;
    /* 10 */ u8 shape;
    /* 11 */ u8 size;
};

void mb_sprite_add_list(const struct MbOam *list, s32 x, s32 y);

#endif /* GUARD_MARIO_BROS_SPRITE_H */
