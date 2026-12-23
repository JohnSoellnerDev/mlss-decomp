#ifndef GUARD_STRUCT_SPLINE_PATH_H
#define GUARD_STRUCT_SPLINE_PATH_H

#include "global.h"

/* One control point of a spline path, in pixels. */
struct SplinePoint
{
    s16 x;
    s16 y;
};

/* A cubic B-spline path through `count` control points. `pos` runs in 16.16 fixed point (one
   segment = 0x10000) and moves on by `speed` each frame. spline_path_start starts a path,
   spline_path_step moves it on, spline_path_clear empties it. */
struct SplinePath
{
    const struct SplinePoint *points;
    u16 count;
    u8 filler6[2];
    s32 speed;
    s32 pos;
};

extern struct SplinePath *gActorSplinePath;

#endif /* GUARD_STRUCT_SPLINE_PATH_H */
