#ifndef GUARD_STRUCT_VEC_H
#define GUARD_STRUCT_VEC_H

#include "global.h"

/* A position, offset or speed: 24.8 fixed point unless noted otherwise */
struct Vec2
{
    s32 x;
    s32 y;
};

#define VEC2_COPY(dst, src) (*(dst) = *(src))

struct Vec3
{
    s32 x;
    s32 y;
    s32 z;
};

#endif /* GUARD_STRUCT_VEC_H */
