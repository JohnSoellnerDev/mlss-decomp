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

        *pa = (a0 * COSINE(a) - SINE(a) * *pb) / 256;
        *pb = (*pb * COSINE(a) + SINE(a) * a0) / 256;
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

/* The dot product of two vectors that are in three variables each (nX, nY, nZ) */
#define DOT(n, m) (n##X * m##X + n##Y * m##Y + n##Z * m##Z)

/* The shade of a face, between dark (turned away from the light) and lit (looks at it): cosine (8.8) is that of
 * the angle between its normal and the direction of the light. */
#define SHADE_BY_LIGHT(cosine, dark, lit) (((cosine) + 256) * ((lit) - (dark)) / 512 + (dark))

/* Mixing a colour with black or white: SHADE_SETUP works out the numbers for a shade from -32 (black) to 32
 * (white), shade_color applies them. */
#define SHADE_SETUP(shade, factor, addRB, addG) \
    if (shade < 0)                              \
    {                                           \
        factor = shade + 32;                    \
        addRB = 0;                              \
        addG = 0;                               \
    }                                           \
    else                                        \
    {                                           \
        factor = 32 - shade;                    \
        addRB = (shade << 5) | (shade << 15);   \
        addG = shade << 10;                     \
    }

#define RGB_RED_AND_BLUE 0x7C1F
#define RGB_GREEN 0x3E0

static inline u32 shade_color(u32 color, u32 factor, u32 addRB, u32 addG)
{
    u32 redBlue = color & RGB_RED_AND_BLUE;
    u32 green = color & RGB_GREEN;

    return (((redBlue * factor + addRB) >> 5) & RGB_RED_AND_BLUE) |
           (((green * factor + addG) >> 5) & RGB_GREEN);
}

#endif /* GUARD_EFFECT_MODEL_DEFS_H */
