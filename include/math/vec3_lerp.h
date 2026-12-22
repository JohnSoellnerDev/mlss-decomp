#ifndef GUARD_MATH_VEC3_LERP_H
#define GUARD_MATH_VEC3_LERP_H

#include "global.h"
#include "struct/triple.h"

struct MiniObj;
struct Triple;

/* Interpolation, smoothstep, random roll, three-component vector helpers and small object field getters. */

s32 lerp_step_08164EE0(s32 from, s32 to, s32 steps, s32 step);
u32 smoothstep_lerp(s32 start, s32 end, s32 steps, s32 step);
u32 rand_scaled(u32 lo, u32 span);
void vec3_sub_ops(struct Triple *dst, struct Triple *src);
void triple_sub_to(struct Triple *dst, struct Triple *a, struct Triple *b);
void triple_add(struct Triple *dst, struct Triple *src);
void vec3_add_to(struct Triple *dst, struct Triple *a, struct Triple *b);
void triple_copy(struct Triple *dst, struct Triple *src);
void triple_set(struct Triple *dst, s32 x, s32 y, s32 z);
s32 obj_field_getters(struct MiniObj *obj);
u32 obj_get_unk20(struct MiniObj *obj);
s32 obj_sum_unk1c_unk3c(struct MiniObj *obj);
u32 obj_get_unk18(struct MiniObj *obj);
u32 obj_get_unk8(struct MiniObj *obj);
u32 obj_get_unk4(struct MiniObj *obj);
u32 obj_get_unk0(struct MiniObj *obj);

#endif /* GUARD_MATH_VEC3_LERP_H */
