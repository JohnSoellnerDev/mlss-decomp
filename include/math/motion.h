#ifndef GUARD_MATH_MOTION_H
#define GUARD_MATH_MOTION_H

#include "global.h"
#include "script/script_vars.h"
#include "system/ram_routines.h"

/* Start speed of a jump that rises to `height` and slows down by `gravity` per frame. */
inline s32 jump_speed(s32 height, s32 gravity)
{
    return (gSqrt(gravity * gravity + 8 * height * gravity) - gravity) / 2;
}

/* Acceleration (negative) that stops a movement of `speed` per frame after `distance`, rounded. */
inline s32 stop_accel(s32 speed, s32 distance)
{
    s32 divisor = speed + 2 * distance;

    return DIV(-speed * speed + divisor / 2, divisor);
}

/* vector_angle turned into one of the eight directions (0-7, clockwise from up) is (angle + 0x1000) >> 13, and
 * into a heading, 256ths of a turn, (angle + 16) >> 8. A zero vector has no direction (-1) and no heading. */
#define NO_HEADING 0xFF

#endif /* GUARD_MATH_MOTION_H */
