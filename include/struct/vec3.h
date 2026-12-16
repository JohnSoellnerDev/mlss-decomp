#ifndef GUARD_STRUCT_VEC3_H
#define GUARD_STRUCT_VEC3_H

#include "global.h"

struct Vec3
{
    s32 x;
    s32 y;
    s32 z;
    u8 fillerC[0x10 - 0xC];
    const void *cb10;
};

#endif // GUARD_STRUCT_VEC3_H
