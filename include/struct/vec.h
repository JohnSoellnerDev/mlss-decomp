#ifndef GUARD_STRUCT_VEC_H
#define GUARD_STRUCT_VEC_H

#include "global.h"
#include "struct/map_units.h"

/* A position, offset or speed: 24.8 fixed point unless noted otherwise */
struct Vec2
{
    s32 x;
    s32 y;
};

/* A scroll position, as a point or by axis. Because it is a union the compiler reads it again after every store
 * (docs/matching.md). */
union ScrollPos
{
    struct Vec2 pos;
    s32 axis[2];
};

#define VEC2_COPY(dst, src) (*(dst) = *(src))

struct Vec3
{
    s32 x;
    s32 y;
    s32 z;
};

#endif /* GUARD_STRUCT_VEC_H */
