#ifndef GUARD_MATH_VEC3_H
#define GUARD_MATH_VEC3_H

#include "global.h"
#include "math/matrix.h"

extern const u8 gVectorClass[];

/* A vector as an object, for the 3D models */
struct Vector
{
    s32 x;
    s32 y;
    s32 z;
    u8 fillerC[0x10 - 0xC];
    const void *vtable;
};

void mat4_set_identity(struct Mat4 *mat);
void mat4_translate_v(struct Mat4 *m, struct Vector *v);
void mat4_rotate_yxz_v(struct Mat4 *m, struct Vector *v);
void mat4_rotate_zxy_v(struct Mat4 *m, struct Vector *v);
void mat4_scale_v(struct Mat4 *m, struct Vector *v);
struct Mat4 *mat4_mul_by(struct Mat4 *lhs, struct Mat4 *rhs);
struct Mat4 *mat4_add(struct Mat4 *dst, struct Mat4 *a, struct Mat4 *b);
void mat4_copy(struct Mat4 *dst, struct Mat4 *src);
void mat4_destroy(struct Mat4 *obj, u32 flags);

struct Mat4 *mat4_new(struct Mat4 *m, s32 e0, s32 e1, s32 e2, s32 e3, s32 e4, s32 e5, s32 e6, s32 e7, s32 e8,
                      s32 e9, s32 e10, s32 e11, s32 e12, s32 e13, s32 e14, s32 e15);
void mat4_new_copy(struct Mat4 *dst, struct Mat4 *src);
struct Mat4 *mat4_new_identity(struct Mat4 *m);

struct Vector *vector_transform_to(struct Vector *dst, struct Vector *v, struct Mat4 *m);
struct Vector *vector_transform(struct Vector *point, struct Mat4 *matrix);
void vector_normalize(struct Vector *v);
s32 vector_length(struct Vector *v);

struct Vector *vector_cross(struct Vector *v, struct Vector *other);
struct Vector *vector_cross_to_2(struct Vector *dst, struct Vector *a, struct Vector *b);
s32 vector_dot(struct Vector *a, struct Vector *b);
void vector_zero(struct Vector *v);
struct Vector *vector_scale(struct Vector *v, s32 scale);
struct Vector *vector_scale_to(struct Vector *dst, struct Vector *src, s32 scale);
struct Vector *vector_cross_2(struct Vector *a, struct Vector *b);
struct Vector *vector_cross_to(struct Vector *dst, struct Vector *a, struct Vector *b);
struct Vector *vector_negate_to(struct Vector *dst, struct Vector *src);

void vector_sub(struct Vector *a, struct Vector *b);
struct Vector *vector_sub_to(struct Vector *dst, struct Vector *a, struct Vector *b);
void vector_add(struct Vector *dst, struct Vector *src);
struct Vector *vector_add_to(struct Vector *dst, struct Vector *a, struct Vector *b);
void vector_copy(struct Vector *dst, struct Vector *src);

void vector_destroy(struct Vector *obj, u32 flags);
struct Vector *vector_new_copy(struct Vector *dst, struct Vector *src);
struct Vector *vector_new(struct Vector *v, s32 x, s32 y, s32 z);
struct Vector *vector_new_zero(struct Vector *v);

/* The constructors and the destructor, which were inline functions */
static inline void vector_construct(struct Vector *v)
{
    v->vtable = gVectorClass;
    vector_zero(v);
}

static inline void vector_build(struct Vector *v, s32 x, s32 y, s32 z)
{
    v->vtable = gVectorClass;
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline void vector_destruct(struct Vector *v)
{
    v->vtable = gVectorClass;
}

static inline void mat4_construct(struct Mat4 *m)
{
    m->vtable = gMat4Class;
    mat4_set_identity(m);
}

#endif /* GUARD_MATH_VEC3_H */
