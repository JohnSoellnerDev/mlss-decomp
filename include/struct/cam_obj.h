#ifndef GUARD_STRUCT_CAM_OBJ_H
#define GUARD_STRUCT_CAM_OBJ_H

#include "global.h"
#include "struct/vec2.h"

struct Sprite;

struct HblankLine
{
    u16 scrollX;               /* BG2HOFS */
    u16 scrollY;               /* BG2VOFS */
    u16 blend;               /* BLDALPHA: EVA | EVB << 8 */
    u16 unk6;
};

#define CAM_FLAG_ON 1      /* the lines give BG2's scroll and blend */
#define CAM_FLAG_GROWING 4 /* scale grows towards targetScale, else it shrinks */

/* The circle of light around hero A in the first transition scene, which BG2 draws scanline by scanline
 * (irq_hblank_fx_bg). The second scene's struct IrisObj is the same without the lines. 24.8 fixed point. */
struct CamObj
{
    struct HblankLine lines[0xA0];
    struct Vec2 scroll; /* minus the centre */
    struct Vec2 offset; /* the centre, from the hero; the D-pad moves it */
    s16 wobbleX;        /* added to the offset each frame of the wobble */
    u8 filler512[2];
    u16 wobbleY;
    u8 filler516[2];
    u16 wobblePhase; /* gCosineTable index, +12 a frame from 1 until it passes 0xFF; 0: no wobble */
    u8 filler51A[2];
    s16 unk51C; /* copy of wobbleY */
    u8 filler51E[2];
    u16 unk520;
    u8 filler522[2];
    struct Sprite *sprite;

    union
    {
        s16 half;
        u8 byte;
    } flags; /* CAM_FLAG_* */

    s32 radius; /* pixels */
    s32 scale;  /* 16.16 */
    s32 targetScale;
    s32 scaleStep;
    s32 unk53C;
};

#endif // GUARD_STRUCT_CAM_OBJ_H
