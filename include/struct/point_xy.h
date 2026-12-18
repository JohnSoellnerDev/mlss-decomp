#ifndef GUARD_STRUCT_POINT_XY_H
#define GUARD_STRUCT_POINT_XY_H

#include "global.h"

/* A position (x, y) in 24.8 fixed point, the start of an object's x/y fields (camera targets). */
struct PointXY
{
    s32 x;
    s32 y;
};

#endif // GUARD_STRUCT_POINT_XY_H
