#ifndef GUARD_MATH_VEC3_LERP_H
#define GUARD_MATH_VEC3_LERP_H

#include "global.h"

struct MiniObj;
struct Vec3;

s32 lerp_step(s32 from, s32 to, s32 steps, s32 step);
u32 smoothstep_lerp(s32 start, s32 end, s32 steps, s32 step);
u32 rand_between(u32 lo, u32 hi);

void vec3_sub(struct Vec3 *dst, struct Vec3 *src);
void vec3_sub_to(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b);
void vec3_add(struct Vec3 *dst, struct Vec3 *src);
void vec3_add_to(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b);
void vec3_copy(struct Vec3 *dst, const struct Vec3 *src);
void vec3_set(struct Vec3 *dst, s32 x, s32 y, s32 z);

#endif /* GUARD_MATH_VEC3_LERP_H */
