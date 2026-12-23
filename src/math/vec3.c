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
    mat->m[0] = 0x100;
    mat->m[1] = 0;
    mat->m[2] = 0;
    mat->m[3] = 0;
    mat->m[4] = 0;
    mat->m[5] = 0x100;
    mat->m[6] = 0;
    mat->m[7] = 0;
    mat->m[8] = 0;
    mat->m[9] = 0;
    mat->m[10] = 0x100;
    mat->m[11] = 0;
    mat->m[12] = 0;
    mat->m[13] = 0;
    mat->m[14] = 0;
    mat->m[15] = 0x100;
}

void mat4_translate_v(struct Mat4 *m, struct Vector *v)
{
    /* Translates matrix m by the vector v. */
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
    lhs->m[0] = product.m[0];
    lhs->m[1] = product.m[1];
    lhs->m[2] = product.m[2];
    lhs->m[3] = product.m[3];
    lhs->m[4] = product.m[4];
    lhs->m[5] = product.m[5];
    lhs->m[6] = product.m[6];
    lhs->m[7] = product.m[7];
    lhs->m[8] = product.m[8];
    lhs->m[9] = product.m[9];
    lhs->m[10] = product.m[10];
    lhs->m[11] = product.m[11];
    lhs->m[12] = product.m[12];
    lhs->m[13] = product.m[13];
    lhs->m[14] = product.m[14];
    lhs->m[15] = product.m[15];
    product.vtable = gMat4Class;
    return lhs;
}

/* dst = a + b */
struct Mat4 *mat4_add(struct Mat4 *dst, struct Mat4 *a, struct Mat4 *b)
{
    s32 sum0;
    s32 sum1;
    s32 sum2;
    s32 sum3;
    s32 sum4;
    s32 sum5;
    s32 sum6;
    s32 sum7;
    s32 sum8;
    s32 sum9;
    s32 sum10;
    s32 sum11;
    s32 sum12;
    s32 sum13;
    s32 sum14;
    s32 sum15;

    sum0 = a->m[0] + b->m[0];
    sum1 = a->m[1] + b->m[1];
    sum2 = a->m[2] + b->m[2];
    sum3 = a->m[3] + b->m[3];
    sum4 = a->m[4] + b->m[4];
    sum5 = a->m[5] + b->m[5];
    sum6 = a->m[6] + b->m[6];
    sum7 = a->m[7] + b->m[7];
    sum8 = a->m[8] + b->m[8];
    sum9 = a->m[9] + b->m[9];
    sum10 = a->m[10] + b->m[10];
    sum11 = a->m[11] + b->m[11];
    sum12 = a->m[12] + b->m[12];
    sum13 = a->m[13] + b->m[13];
    sum14 = a->m[14] + b->m[14];
    sum15 = a->m[15] + b->m[15];
    dst->vtable = gMat4Class;
    dst->m[0] = sum0;
    dst->m[1] = sum1;
    dst->m[2] = sum2;
    dst->m[3] = sum3;
    dst->m[4] = sum4;
    dst->m[5] = sum5;
    dst->m[6] = sum6;
    dst->m[7] = sum7;
    dst->m[8] = sum8;
    dst->m[9] = sum9;
    dst->m[10] = sum10;
    dst->m[11] = sum11;
    dst->m[12] = sum12;
    dst->m[13] = sum13;
    dst->m[14] = sum14;
    dst->m[15] = sum15;
    return dst;
}

void mat4_copy(struct Mat4 *dst, struct Mat4 *src)
{
    dst->m[0] = src->m[0];
    dst->m[1] = src->m[1];
    dst->m[2] = src->m[2];
    dst->m[3] = src->m[3];
    dst->m[4] = src->m[4];
    dst->m[5] = src->m[5];
    dst->m[6] = src->m[6];
    dst->m[7] = src->m[7];
    dst->m[8] = src->m[8];
    dst->m[9] = src->m[9];
    dst->m[10] = src->m[10];
    dst->m[11] = src->m[11];
    dst->m[12] = src->m[12];
    dst->m[13] = src->m[13];
    dst->m[14] = src->m[14];
    dst->m[15] = src->m[15];
}

void mat4_destroy(struct Mat4 *obj, u32 flags)
{
    obj->vtable = gMat4Class;
    if (flags & 1)
        heap_delete(obj);
}

struct Mat4 *mat4_new(struct Mat4 *m, s32 e0, s32 e1, s32 e2, s32 e3, s32 e4, s32 e5, s32 e6, s32 e7, s32 e8,
                      s32 e9, s32 e10, s32 e11, s32 e12, s32 e13, s32 e14, s32 e15)
{
    m->vtable = gMat4Class;
    m->m[0] = e0;
    m->m[1] = e1;
    m->m[2] = e2;
    m->m[3] = e3;
    m->m[4] = e4;
    m->m[5] = e5;
    m->m[6] = e6;
    m->m[7] = e7;
    m->m[8] = e8;
    m->m[9] = e9;
    m->m[10] = e10;
    m->m[11] = e11;
    m->m[12] = e12;
    m->m[13] = e13;
    m->m[14] = e14;
    m->m[15] = e15;
    return m;
}

void mat4_new_copy(struct Mat4 *dst, struct Mat4 *src)
{
    dst->vtable = gMat4Class;
    dst->m[0] = src->m[0];
    dst->m[1] = src->m[1];
    dst->m[2] = src->m[2];
    dst->m[3] = src->m[3];
    dst->m[4] = src->m[4];
    dst->m[5] = src->m[5];
    dst->m[6] = src->m[6];
    dst->m[7] = src->m[7];
    dst->m[8] = src->m[8];
    dst->m[9] = src->m[9];
    dst->m[10] = src->m[10];
    dst->m[11] = src->m[11];
    dst->m[12] = src->m[12];
    dst->m[13] = src->m[13];
    dst->m[14] = src->m[14];
    dst->m[15] = src->m[15];
}

struct Mat4 *mat4_new_identity(struct Mat4 *m)
{
    m->vtable = gMat4Class;
    mat4_set_identity(m);
    return m;
}

/* dst = v * m, with the translation in the last row of m. dst may be v. */
struct Vector *vector_transform_to(struct Vector *dst, struct Vector *v, struct Mat4 *m)
{
    struct Vector result;

    result.vtable = gVectorClass;
    vector_zero(&result);
    result.x = v->x * m->m[0] + v->y * m->m[4] + v->z * m->m[8] + m->m[12];
    result.y = v->x * m->m[1] + v->y * m->m[5] + v->z * m->m[9] + m->m[13];
    result.z = v->x * m->m[2] + v->y * m->m[6] + v->z * m->m[10] + m->m[14];
    dst->vtable = gVectorClass;
    vector_copy(dst, &result);
    result.vtable = gVectorClass;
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
    result.vtable = gVectorClass;
    return point;
}

/* Makes v 0x100 (1.0) long. */
void vector_normalize(struct Vector *v)
{
    s32 invLength = DIV(0x10000, SQRT(v->x * v->x + v->y * v->y + v->z * v->z));

    v->x = DIV(v->x * invLength, 0x100);
    v->y = DIV(v->y * invLength, 0x100);
    v->z = DIV(v->z * invLength, 0x100);
}

s32 vector_length(struct Vector *v)
{
    return SQRT(v->x * v->x + v->y * v->y + v->z * v->z);
}

static inline struct Vector *vector_cross_store(struct Vector *dst, struct Vector *a, struct Vector *b)
{
    struct Vector tmp;
    s32 x = a->y * b->z - a->z * b->y;
    s32 y = a->z * b->x - a->x * b->z;
    s32 z = a->x * b->y - a->y * b->x;

    tmp.vtable = gVectorClass;
    tmp.x = x;
    tmp.y = y;
    tmp.z = z;
    memcpy(&tmp, &tmp, sizeof tmp);
    dst->x = tmp.x;
    dst->y = tmp.y;
    dst->z = tmp.z;
    tmp.vtable = gVectorClass;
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

/* scale: 0x100 = 1.0 */
struct Vector *vector_scale(struct Vector *v, s32 scale)
{
    v->x = DIV(v->x * scale, 0x100);
    v->y = DIV(v->y * scale, 0x100);
    v->z = DIV(v->z * scale, 0x100);
    return v;
}

/* dst = src * scale, a whole number */
struct Vector *vector_scale_to(struct Vector *dst, struct Vector *src, s32 scale)
{
    s32 x = src->x * scale;
    s32 y = src->y * scale;
    s32 z = src->z * scale;

    dst->vtable = gVectorClass;
    dst->x = x;
    dst->y = y;
    dst->z = z;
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
    s32 x = a->y * b->z - a->z * b->y;
    s32 y = a->z * b->x - a->x * b->z;
    s32 z = a->x * b->y - a->y * b->x;

    dst->vtable = gVectorClass;
    dst->x = x;
    dst->y = y;
    dst->z = z;
    return dst;
}

/* dst = -src */
struct Vector *vector_negate_to(struct Vector *dst, struct Vector *src)
{
    s32 x = -src->x;
    s32 y = -src->y;
    s32 z = -src->z;

    dst->vtable = gVectorClass;
    dst->x = x;
    dst->y = y;
    dst->z = z;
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
    s32 x = a->x - b->x;
    s32 y = a->y - b->y;
    s32 z = a->z - b->z;

    dst->vtable = gVectorClass;
    dst->x = x;
    dst->y = y;
    dst->z = z;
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
    s32 x = a->x + b->x;
    s32 y = a->y + b->y;
    s32 z = a->z + b->z;

    dst->vtable = gVectorClass;
    dst->x = x;
    dst->y = y;
    dst->z = z;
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
    obj->vtable = gVectorClass;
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
    v->vtable = gVectorClass;
    v->x = x;
    v->y = y;
    v->z = z;
    return v;
}

struct Vector *vector_new_zero(struct Vector *v)
{
    v->vtable = gVectorClass;
    vector_zero(v);
    return v;
}
