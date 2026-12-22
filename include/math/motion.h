#ifndef GUARD_MATH_MOTION_H
#define GUARD_MATH_MOTION_H

#include "global.h"
#include "system/ram_routines.h"

/* Start speed of a jump that rises to `height` and slows down by `gravity` per frame. */
static inline s32 jump_speed(s32 height, s32 gravity)
{
    return (SQRT(gravity * gravity + 8 * height * gravity) - gravity) / 2;
}

/* Acceleration (negative) that stops a movement of `speed` per frame after `distance`, rounded. */
static inline s32 stop_accel(s32 speed, s32 distance)
{
    s32 divisor = speed + 2 * distance;

    return DIV(-speed * speed + divisor / 2, divisor);
}

#endif // GUARD_MATH_MOTION_H
