/* agbcc: -fno-builtin */
/* Interpolation, smoothstep, random roll, three-component vector helpers and small object field
 * getters. */

#include "global.h"
#include "system/ram_routines.h"
#include "math/vec3_lerp.h"
#include "struct/mini_obj.h"

extern u32 gLerpRandSeed;

/* The value between from and to after `step` of `steps` steps. steps is at least 1, and step is kept within 0..steps. */
s32 lerp_step(s32 from, s32 to, s32 steps, s32 step)
{
    s32 count = steps;

    if (count <= 0)
    {
        count = 1;
    }
    if (step < 0)
    {
        step = 0;
    }
    if (step > count)
    {
        step = count;
    }
    return from + DIV((to - from) * step, count);
}

/* The same, slow at both ends (3t^2 - 2t^3) */
u32 smoothstep_lerp(s32 start, s32 end, s32 steps, s32 step)
{
    s32 divOff;
    s32 (*divide)(s32, s32);
    s32 (*divide2)(s32, s32);
    s32 start3;
    s32 first;
    s32 second;

    if (steps <= 0)
    {
        steps = 1;
    }
    if (step < 0)
    {
        step = 0;
    }
    if (step > steps)
    {
        step = steps;
    }
    divOff = iwram_div - iwram_sqrt;
    divide = (s32 (*)(s32, s32))gMathRoutines;
    divide = divide + divOff;
    start3 = start * 3;
    first = divide(divide((end * 3 - start3) * step, steps) * step, steps);
    divide2 = (s32 (*)(s32, s32))gMathRoutines;
    divide2 = divide2 + divOff;
    second = divide2(divide2(divide2((start - end) * 2 * step, steps) * step, steps) * step, steps);
    return second + first + start;
}

/* A random number from lo on, over about span */
u32 rand_scaled(u32 lo, u32 span)
{
    u32 seed;
    u32 rnd;
    u32 last;
    u32 (*scale)(u32, u32, u32);

    seed = gLerpRandSeed * 0x41c64e6d + 0x3039;
    gLerpRandSeed = seed;
    scale = MATH_ROUTINE(u32 (*)(u32, u32, u32), iwram_modulo);
    rnd = (seed & 0x7fffffff) >> 16;
    last = lo - 1;
    return scale(rnd, span - last, last) + lo;
}

void vec3_sub(struct Vec3 *dst, struct Vec3 *src)
{
    dst->x -= src->x;
    dst->y -= src->y;
    dst->z -= src->z;
}

/* dst = a - b */
void vec3_sub_to(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b)
{
    dst->x = a->x - b->x;
    dst->y = a->y - b->y;
    dst->z = a->z - b->z;
}

void vec3_add(struct Vec3 *dst, struct Vec3 *src)
{
    dst->x += src->x;
    dst->y += src->y;
    dst->z += src->z;
}

/* dst = a + b */
void vec3_add_to(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b)
{
    dst->x = a->x + b->x;
    dst->y = a->y + b->y;
    dst->z = a->z + b->z;
}

void vec3_copy(struct Vec3 *dst, struct Vec3 *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

void vec3_set(struct Vec3 *dst, s32 x, s32 y, s32 z)
{
    dst->x = x;
    dst->y = y;
    dst->z = z;
}

/* The line of the screen at which the object is drawn */
s32 mini_obj_get_screen_y(struct MiniObj *obj)
{
    return obj->pos.y + obj->jumpY + obj->pos.z;
}

u32 mini_obj_get_z(struct MiniObj *obj)
{
    return obj->pos.z;
}

s32 mini_obj_get_height(struct MiniObj *obj)
{
    return obj->pos.y + obj->jumpY;
}

u32 mini_obj_get_x(struct MiniObj *obj)
{
    return obj->pos.x;
}

u32 mini_obj_get_next(struct MiniObj *obj)
{
    return (u32)obj->next;
}

u32 mini_obj_get_prev(struct MiniObj *obj)
{
    return (u32)obj->prev;
}

u32 mini_obj_get_kind(struct MiniObj *obj)
{
    return obj->kind;
}
