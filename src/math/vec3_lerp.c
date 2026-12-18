/* agbcc: -fno-builtin */
/* Interpolation, smoothstep, random roll, three-component vector helpers and small object field
 * getters. */

#include "global.h"
#include "structs.h"
#include "system/ram_routines.h"
#include "math/vec3_lerp.h"

struct Obj
{
    u32 unk0;
    struct Obj *unk4;
    struct Obj *unk8;
    const void *unkC;
    void *unk10;
    void *unk14;
    s32 unk18;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
    s32 unk28;
    s32 unk2C;
    s32 unk30;
    s32 unk34;
    s32 unk38;
    s32 unk3C;
    u32 unk40;
    const void *unk44;
    u16 unk48;
    u16 unk4A;
    u16 unk4C;
    u8 filler4E[0x52 - 0x4E];
    u16 unk52;
    u16 unk54;
    u16 unk56;
    u16 unk58;
    u16 unk5A;
    u8 filler5C[0x64 - 0x5C];
    void *unk64;
};
extern u32 gUnk_03001028;

/* Linear interpolation between from and to in steps: returns from + (to - from) * step / steps, with
   steps at least 1 and step clamped to 0..steps. */
s32 lerp_step_08164EE0(s32 from, s32 to, s32 steps, s32 step)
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
    return from + MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)((to - from) * step, count);
}

/* Eases from start to end over `steps` steps (smoothstep: 3t^2 - 2t^3 with t = step / steps),
 * using the game's integer divide from gMathRoutines. */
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
    divOff = (u32)iwram_div - (u32)iwram_sqrt;
    divide = (s32 (*)(s32, s32))gMathRoutines;
    divide = (s32 (*)(s32, s32))((u8 *)divide + divOff);
    start3 = start * 3;
    first = divide(divide((end * 3 - start3) * step, steps) * step, steps);
    divide2 = (s32 (*)(s32, s32))gMathRoutines;
    divide2 = (s32 (*)(s32, s32))((u8 *)divide2 + divOff);
    second = divide2(divide2(divide2((start - end) * 2 * step, steps) * step, steps) * step, steps);
    return second + first + start;
}

/* Pseudo-random value from the game's LCG (gUnk_03001028 is its seed), scaled by the
   IWRAM math routine: returns a value starting at lo, spread over about span. */
u32 rand_scaled(u32 lo, u32 span)
{
    u32 seed;
    u32 rnd;
    u32 last;
    u32 (*scale)(u32, u32, u32);

    seed = gUnk_03001028 * 0x41c64e6d + 0x3039;
    gUnk_03001028 = seed;
    scale = MATH_ROUTINE(u32 (*)(u32, u32, u32), iwram_math_08199424);
    rnd = (seed & 0x7fffffff) >> 16;
    last = lo - 1;
    return scale(rnd, span - last, last) + lo;
}

/* dst -= src, component by component. */
void vec3_sub_ops(struct Triple *dst, struct Triple *src)
{
    dst->x -= src->x;
    dst->y -= src->y;
    dst->z -= src->z;
}

/* dst = a - b, component by component (the mirror of vec3_add_to). */
void triple_sub_to(struct Triple *dst, struct Triple *a, struct Triple *b)
{
    dst->x = a->x - b->x;
    dst->y = a->y - b->y;
    dst->z = a->z - b->z;
}

/* Adds src to dst component by component (dst += src). */
void triple_add(struct Triple *dst, struct Triple *src)
{
    dst->x += src->x;
    dst->y += src->y;
    dst->z += src->z;
}

/* Adds two Triples component by component: dst = a + b. dst may be a or b. */
void vec3_add_to(struct Triple *dst, struct Triple *a, struct Triple *b)
{
    dst->x = a->x + b->x;
    dst->y = a->y + b->y;
    dst->z = a->z + b->z;
}

/* Copies src into dst, component by component (dst = src). */
void triple_copy(struct Triple *dst, struct Triple *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

/* Sets all three components of dst to x, y and z. */
void triple_set(struct Triple *dst, s32 x, s32 y, s32 z)
{
    dst->x = x;
    dst->y = y;
    dst->z = z;
}

/* Returns the sum of the object's unk1C, unk3C and unk20 fields (the same as obj_sum_unk1c_unk3c plus unk20). */
s32 obj_field_getters(struct Obj *obj)
{
    return obj->unk1C + obj->unk3C + obj->unk20;
}

/* Returns the object's unk20 word (its purpose is not known yet). */
u32 obj_get_unk20(struct Obj *obj)
{
    return obj->unk20;
}

/* Returns the object's unk1C plus its unk3C (obj_field_getters adds unk20 to this sum). */
s32 obj_sum_unk1c_unk3c(struct Obj *obj)
{
    return obj->unk1C + obj->unk3C;
}

/* Returns the object's unk18 field (its 32-bit value at +0x18). */
u32 obj_get_unk18(struct Obj *obj)
{
    return obj->unk18;
}

/* Returns the object's unk8 word (its purpose is not known yet). */
u32 obj_get_unk8(struct Obj *obj)
{
    return (u32)obj->unk8;
}

/* Returns the object's unk4 pointer (another object it links to; its purpose is not known yet). */
u32 obj_get_unk4(struct Obj *obj)
{
    return (u32)obj->unk4;
}

/* Returns the object's unk0 word (its purpose is not known yet). */
u32 obj_get_unk0(struct Obj *obj)
{
    return obj->unk0;
}
