#ifndef GUARD_EFFECT_MODEL_DEFS_H
#define GUARD_EFFECT_MODEL_DEFS_H

#include "global.h"
#include "struct/vec.h"
#include "system/ram_routines.h"

/* A vertex of a model: its position as drawn, worked out from the one of the source triangles */
struct ModelVertex
{
    struct Vec3 pos;
    const struct Vec3 *src;
};

/* A triangle of a model: its corners (in the source triangles the positions, in the built model the pos of
 * its vertices) and the tile or colour it is drawn with */
struct ModelFace
{
    const struct Vec3 *v[3];
    u16 tile;
    u16 filler;
};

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

extern u8 tile_rect_fill[];

/* The index of v in a model's list of distinct vertices (it is in it). */
inline s32 model_find_vertex(const struct Vec3 **verts, const struct Vec3 *v)
{
    s32 i;

    for (i = 0;; i++)
    {
        if (verts[i] == v)
            return i;
    }
}

#define RGB_RED_AND_BLUE 0x7C1F
#define RGB_GREEN        0x3E0

#endif /* GUARD_EFFECT_MODEL_DEFS_H */
