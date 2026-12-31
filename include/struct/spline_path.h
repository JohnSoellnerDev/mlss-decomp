#ifndef GUARD_STRUCT_SPLINE_PATH_H
#define GUARD_STRUCT_SPLINE_PATH_H

#include "global.h"

/* A cubic B-spline path through `count` control points. `pos` runs in 16.16 fixed point (one
   segment = 0x10000) and moves on by `speed` each frame. SplinePath::start starts a path,
   SplinePath::step moves it on, SplinePath() empties it. */
class SplinePath
{
public:
    const s16 (*points)[2]; /* x and y of each */
    u16 count;
    u8 filler6[2];
    s32 speed;
    s32 pos;

    SplinePath();
    bool step(s32 *outX, s32 *outY);
    void start(const s16 (*points)[2], u16 count, s16 speed);
};

extern struct SplinePath *gActorSplinePath;

#endif /* GUARD_STRUCT_SPLINE_PATH_H */
