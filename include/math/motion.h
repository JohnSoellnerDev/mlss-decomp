#ifndef GUARD_MATH_MOTION_H
#define GUARD_MATH_MOTION_H

#include "global.h"
#include "script/script_vars.h"
#include "system/ram_routines.h"

/* Start speed of a jump that rises to `height` and slows down by `gravity` per frame. */
inline s32 jump_speed(s32 height, s32 gravity)
{
    return (SQRT(gravity * gravity + 8 * height * gravity) - gravity) / 2;
}

/* Acceleration (negative) that stops a movement of `speed` per frame after `distance`, rounded. */
inline s32 stop_accel(s32 speed, s32 distance)
{
    s32 divisor = speed + 2 * distance;

    return DIV(-speed * speed + divisor / 2, divisor);
}

/* The nearest of the eight directions (0-7, clockwise from up) of a vector, -1 for a zero vector */
#define VECTOR_DIR8(dx, dy) (((dx) | (dy)) != 0 ? ((vector_angle(dx, dy) + FULL_TURN / 16) >> 13) & 7 : -1)

#define NO_HEADING 0xFF

/* The direction of a vector as a heading, 256ths of a turn */
#define VECTOR_HEADING(dx, dy) (((dx) | (dy)) != 0 ? (vector_angle(dx, dy) + 16) >> 8 : NO_HEADING)

#endif /* GUARD_MATH_MOTION_H */
