#ifndef GUARD_MATH_VEC3_LERP_H
#define GUARD_MATH_VEC3_LERP_H

#include "global.h"
#include "struct/vec.h"

struct MiniObj;
struct Vec3;

/* Interpolation, smoothstep, random roll, three-component vector helpers and small object field getters. */

s32 lerp_step(s32 from, s32 to, s32 steps, s32 step);
u32 smoothstep_lerp(s32 start, s32 end, s32 steps, s32 step);
u32 rand_scaled(u32 lo, u32 span);
void vec3_sub(struct Vec3 *dst, struct Vec3 *src);
void vec3_sub_to(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b);
void vec3_add(struct Vec3 *dst, struct Vec3 *src);
void vec3_add_to(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b);
void vec3_copy(struct Vec3 *dst, struct Vec3 *src);
void vec3_set(struct Vec3 *dst, s32 x, s32 y, s32 z);
s32 mini_obj_get_screen_y(struct MiniObj *obj);
u32 mini_obj_get_z(struct MiniObj *obj);
s32 mini_obj_get_height(struct MiniObj *obj);
u32 mini_obj_get_x(struct MiniObj *obj);
u32 mini_obj_get_next(struct MiniObj *obj);
u32 mini_obj_get_prev(struct MiniObj *obj);
u32 mini_obj_get_kind(struct MiniObj *obj);

#endif /* GUARD_MATH_VEC3_LERP_H */
