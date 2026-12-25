/* agbcc: -fno-builtin */
/* Vectors of three numbers, and the short functions of the matrices. */

#include <string.h>

#include "global.h"
#include "gfx/t3d_model.h"
#include "math/matrix.h"
#include "math/vec3.h"
#include "system/heap.h"
#include "system/ram_routines.h"

void mat4_set_identity(struct Mat4 *mat)
{
    mat4_load_identity(mat);
}

void mat4_translate_v(struct Mat4 *m, struct Vector *v)
{
    mat4_apply_translate(m, v->x, v->y, v->z);
}

void mat4_rotate_yxz_v(struct Mat4 *m, struct Vector *v)
{
    mat4_apply_rotate_yxz(m, v->x, v->y, v->z);
}

void mat4_rotate_zxy_v(struct Mat4 *m, struct Vector *v)
{
    mat4_apply_rotate_zxy(m, v->x, v->y, v->z);
}

void mat4_scale_v(struct Mat4 *m, struct Vector *v)
{
    mat4_apply_scale(m, v->x, v->y, v->z);
}

/* lhs = lhs * rhs */
struct Mat4 *mat4_mul_by(struct Mat4 *lhs, struct Mat4 *rhs)
{
    struct Mat4 product;

    mat4_mul(&product, lhs, rhs);
    mat4_copy_temp(lhs, &product);
    return lhs;
}

/* dst = a + b */
struct Mat4 *mat4_add(struct Mat4 *dst, struct Mat4 *a, struct Mat4 *b)
{
    mat4_build(dst, a->m[0] + b->m[0], a->m[1] + b->m[1], a->m[2] + b->m[2], a->m[3] + b->m[3],
               a->m[4] + b->m[4], a->m[5] + b->m[5], a->m[6] + b->m[6], a->m[7] + b->m[7], a->m[8] + b->m[8],
               a->m[9] + b->m[9], a->m[10] + b->m[10], a->m[11] + b->m[11], a->m[12] + b->m[12],
               a->m[13] + b->m[13], a->m[14] + b->m[14], a->m[15] + b->m[15]);
    return dst;
}

void mat4_copy(struct Mat4 *dst, struct Mat4 *src)
{
    mat4_assign(dst, src);
}

void mat4_destroy(struct Mat4 *obj, u32 flags)
{
    mat4_destruct(obj);
    if (flags & 1)
        heap_delete(obj);
}

struct Mat4 *mat4_new(struct Mat4 *m, s32 e0, s32 e1, s32 e2, s32 e3, s32 e4, s32 e5, s32 e6, s32 e7, s32 e8,
                      s32 e9, s32 e10, s32 e11, s32 e12, s32 e13, s32 e14, s32 e15)
{
    mat4_build(m, e0, e1, e2, e3, e4, e5, e6, e7, e8, e9, e10, e11, e12, e13, e14, e15);
    return m;
}

void mat4_new_copy(struct Mat4 *dst, struct Mat4 *src)
{
    dst->vtable = gMat4Class;
    mat4_assign(dst, src);
}

struct Mat4 *mat4_new_identity(struct Mat4 *m)
{
    mat4_construct(m);
    return m;
}

/* dst = v * m, with the translation in the last row of m. dst may be v. */
struct Vector *vector_transform_to(struct Vector *dst, struct Vector *v, struct Mat4 *m)
{
    struct Vector result;

    vector_construct(&result);
    result.x = v->x * m->m[0] + v->y * m->m[4] + v->z * m->m[8] + m->m[12];
    result.y = v->x * m->m[1] + v->y * m->m[5] + v->z * m->m[9] + m->m[13];
    result.z = v->x * m->m[2] + v->y * m->m[6] + v->z * m->m[10] + m->m[14];
    dst->vtable = gVectorClass;
    vector_copy(dst, &result);
    vector_destruct(&result);

    return dst;
}

/* The same in place */
struct Vector *vector_transform(struct Vector *point, struct Mat4 *matrix)
{
    struct Vector result;

    vector_transform_to(&result, point, matrix);
    point->x = result.x;
    point->y = result.y;
    point->z = result.z;
    vector_destruct(&result);

    return point;
}

/* Makes v 1.0 (FIXED(1)) long. */
void vector_normalize(struct Vector *v)
{
    s32 invLength = DIV(FIXED(1) * 256, SQRT(v->x * v->x + v->y * v->y + v->z * v->z));

    v->x = DIV(v->x * invLength, 256);
    v->y = DIV(v->y * invLength, 256);
    v->z = DIV(v->z * invLength, 256);
}

s32 vector_length(struct Vector *v)
{
    return SQRT(v->x * v->x + v->y * v->y + v->z * v->z);
}

static inline struct Vector *vector_cross_store(struct Vector *dst, struct Vector *a, struct Vector *b)
{
    struct Vector product;

    vector_build(&product, a->y * b->z - a->z * b->y, a->z * b->x - a->x * b->z, a->x * b->y - a->y * b->x);
    memcpy(&product, &product, sizeof product); /* the result of the operator, copied to its own place */
    dst->x = product.x;
    dst->y = product.y;
    dst->z = product.z;
    vector_destruct(&product);

    return dst;
}

/* v = v x other */
struct Vector *vector_cross(struct Vector *v, struct Vector *other)
{
    return vector_cross_store(v, v, other);
}

/* dst = a x b */
struct Vector *vector_cross_to_2(struct Vector *dst, struct Vector *a, struct Vector *b)
{
    return vector_cross_store(dst, a, b);
}

s32 vector_dot(struct Vector *a, struct Vector *b)
{
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

void vector_zero(struct Vector *v)
{
    v->x = 0;
    v->y = 0;
    v->z = 0;
}

/* scale: FIXED(1) leaves v as it is */
struct Vector *vector_scale(struct Vector *v, s32 scale)
{
    v->x = DIV(v->x * scale, 256);
    v->y = DIV(v->y * scale, 256);
    v->z = DIV(v->z * scale, 256);

    return v;
}

/* dst = src * scale, a whole number */
struct Vector *vector_scale_to(struct Vector *dst, struct Vector *src, s32 scale)
{
    vector_build(dst, src->x * scale, src->y * scale, src->z * scale);
    return dst;
}

/* a = a x b, a second time */
struct Vector *vector_cross_2(struct Vector *a, struct Vector *b)
{
    return vector_cross_store(a, a, b);
}

/* dst = a x b */
struct Vector *vector_cross_to(struct Vector *dst, struct Vector *a, struct Vector *b)
{
    vector_build(dst, a->y * b->z - a->z * b->y, a->z * b->x - a->x * b->z, a->x * b->y - a->y * b->x);
    return dst;
}

/* dst = -src */
struct Vector *vector_negate_to(struct Vector *dst, struct Vector *src)
{
    vector_build(dst, -src->x, -src->y, -src->z);
    return dst;
}

void vector_sub(struct Vector *a, struct Vector *b)
{
    a->x -= b->x;
    a->y -= b->y;
    a->z -= b->z;
}

/* dst = a - b */
struct Vector *vector_sub_to(struct Vector *dst, struct Vector *a, struct Vector *b)
{
    vector_build(dst, a->x - b->x, a->y - b->y, a->z - b->z);
    return dst;
}

void vector_add(struct Vector *dst, struct Vector *src)
{
    dst->x += src->x;
    dst->y += src->y;
    dst->z += src->z;
}

/* dst = a + b */
struct Vector *vector_add_to(struct Vector *dst, struct Vector *a, struct Vector *b)
{
    vector_build(dst, a->x + b->x, a->y + b->y, a->z + b->z);
    return dst;
}

void vector_copy(struct Vector *dst, struct Vector *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

void vector_destroy(struct Vector *obj, u32 flags)
{
    vector_destruct(obj);
    if (flags & 1)
        heap_delete(obj);
}

struct Vector *vector_new_copy(struct Vector *dst, struct Vector *src)
{
    dst->vtable = gVectorClass;
    vector_copy(dst, src);
    return dst;
}

struct Vector *vector_new(struct Vector *v, s32 x, s32 y, s32 z)
{
    vector_build(v, x, y, z);
    return v;
}

struct Vector *vector_new_zero(struct Vector *v)
{
    vector_construct(v);
    return v;
}
