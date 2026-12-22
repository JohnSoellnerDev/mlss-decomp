#ifndef GUARD_STRUCT_VEC2_H
#define GUARD_STRUCT_VEC2_H

#include "global.h"

/* A position, offset or speed: 24.8 fixed point unless noted otherwise */
struct Vec2
{
    s32 x;
    s32 y;
};

#define VEC2_COPY(dst, src) (*(dst) = *(src))

#endif // GUARD_STRUCT_VEC2_H
