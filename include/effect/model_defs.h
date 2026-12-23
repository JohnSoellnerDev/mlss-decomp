#ifndef GUARD_EFFECT_MODEL_DEFS_H
#define GUARD_EFFECT_MODEL_DEFS_H

#include "global.h"
#include "struct/vec.h"
#include "system/ram_routines.h"

/* A link of a chain moved by chain_links_step: each link is pulled back to within len of its neighbours.
 * 24.8 fixed point. */
struct ChainLink
{
    s16 len;
    u8 moves; /* bit 0 */
    u8 filler3;
    s32 vx;
    s32 vy;
    s32 vz;
    s32 x;
    s32 y;
    s32 z;
    u8 filler1C[0x28 - 0x1C];
};

/* RAM copies of REG_BG0HOFS..REG_BG3VOFS (HOFS, VOFS per BG) */
extern u8 tile_rect_fill[];

/* The index of v in a model's list of distinct vertices (it is in it). */
static inline s32 model_find_vertex(const struct Vec3 **verts, const struct Vec3 *v)
{
    s32 i;

    for (i = 0;; i++)
    {
        if (verts[i] == v)
            return i;
    }
}

/* Rotates the pair (*pa, *pb) by the angle's high byte (gCosineTable/gSineTable at 1/64, 8.8 result). */
static inline void spin_rotate(s32 *pa, s32 *pb, s32 angle)
{
    u8 a = angle / 256;

    if (a != 0)
    {
        s32 a0 = *pa;

        *pa = (a0 * (gCosineTable[a] / 64) - (gSineTable[a] / 64) * *pb) / 256;
        *pb = (*pb * (gCosineTable[a] / 64) + (gSineTable[a] / 64) * a0) / 256;
    }
}

/* Turns a point around the three axes by the angles of a model or mesh */
#define ROTATE_XYZ(v, model)                          \
    {                                                 \
        spin_rotate(&(v).y, &(v).z, (model)->angleX); \
        spin_rotate(&(v).z, &(v).x, (model)->angleY); \
        spin_rotate(&(v).x, &(v).y, (model)->angleZ); \
    }

/* A number of an affine matrix; a face for which it is too large is left out */
#define AFFINE_PARAM(param, dividend, divisor) \
    param = DIV(dividend, divisor);            \
    if (param > 0x7FFF)                        \
        continue;                              \
    if (param < -0x7FFF)                       \
    continue

#define SET_AFFINE(n, a, b, c, d)                       \
    {                                                   \
        struct OamAffineParams *affine = OAM_AFFINE(n); \
                                                        \
        affine->pa = a;                                 \
        affine->pb = b;                                 \
        affine->pc = c;                                 \
        affine->pd = d;                                 \
    }

#endif /* GUARD_EFFECT_MODEL_DEFS_H */
