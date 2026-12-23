#ifndef GUARD_MATH_MOTION_H
#define GUARD_MATH_MOTION_H

#include "global.h"
#include "script/script_vars.h"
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

/* The nearest of the eight directions (0-7, clockwise from up) of a vector, -1 for a zero vector. */
static inline s32 vector_dir8(s32 dx, s32 dy)
{
    if ((dx | dy) != 0)
        return ((vector_angle(dx, dy) + FULL_TURN / 16) >> 13) & 7;
    return -1;
}

/* The same with -1 as a u16 for a zero vector. */
static inline s32 vector_dir8_u16(s32 dx, s32 dy)
{
    if ((dx | dy) != 0)
        return ((vector_angle(dx, dy) + FULL_TURN / 16) >> 13) & 7;
    return (u16)-1;
}

/* The quarter (0-3) that direction lies in: up, right, down, left. 0 for a zero vector. */
static inline s32 vector_dir4(s32 dx, s32 dy)
{
    if ((dx | dy) != 0)
        return (((vector_angle(dx, dy) + FULL_TURN / 16) >> 13) & 7) >> 1;
    return 0;
}

#define NO_HEADING 0xFF

/* The direction of a vector in 1/256 turns, NO_HEADING for a zero vector. */
static inline s32 vector_heading(s32 dx, s32 dy)
{
    if ((dx | dy) != 0)
        return ((u32)vector_angle(dx, dy) + 16) >> 8;
    return NO_HEADING;
}

/* The same for a speed, which has 16-bit parts. */
static inline s32 speed_dir8(const s16 *vx, const s16 *vy)
{
    if ((*vx | *vy) != 0)
        return ((vector_angle(*vx, *vy) + FULL_TURN / 16) >> 13) & 7;
    return -1;
}

static inline s32 speed_heading(const s16 *vx, const s16 *vy)
{
    if ((*vx | *vy) != 0)
        return ((u32)vector_angle(*vx, *vy) + 16) >> 8;
    return NO_HEADING;
}

#endif /* GUARD_MATH_MOTION_H */
