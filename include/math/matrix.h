#ifndef GUARD_MATH_MATRIX_H
#define GUARD_MATH_MATRIX_H

#include "global.h"
#include "struct/map_units.h"

extern const u8 gMat4Class[];

struct Mat4
{
    s32 m[16]; /* row by row */
    const void *vtable;
};

/* The parts of the class that were inline functions: the constructor with 16 numbers, the destructor,
 * copying */
static inline void mat4_build(struct Mat4 *m, s32 m0, s32 m1, s32 m2, s32 m3, s32 m4, s32 m5, s32 m6, s32 m7,
                              s32 m8, s32 m9, s32 m10, s32 m11, s32 m12, s32 m13, s32 m14, s32 m15)
{
    m->vtable = gMat4Class;
    m->m[0] = m0;
    m->m[1] = m1;
    m->m[2] = m2;
    m->m[3] = m3;

    m->m[4] = m4;
    m->m[5] = m5;
    m->m[6] = m6;
    m->m[7] = m7;

    m->m[8] = m8;
    m->m[9] = m9;
    m->m[10] = m10;
    m->m[11] = m11;

    m->m[12] = m12;
    m->m[13] = m13;
    m->m[14] = m14;
    m->m[15] = m15;
}

static inline void mat4_destruct(struct Mat4 *m)
{
    m->vtable = gMat4Class;
}

static inline void mat4_assign(struct Mat4 *dst, struct Mat4 *src)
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

static inline void mat4_load_identity(struct Mat4 *m)
{
    m->m[0] = FIXED(1);
    m->m[1] = 0;
    m->m[2] = 0;
    m->m[3] = 0;

    m->m[4] = 0;
    m->m[5] = FIXED(1);
    m->m[6] = 0;
    m->m[7] = 0;

    m->m[8] = 0;
    m->m[9] = 0;
    m->m[10] = FIXED(1);
    m->m[11] = 0;

    m->m[12] = 0;
    m->m[13] = 0;
    m->m[14] = 0;
    m->m[15] = FIXED(1);
}

/* dst = temp, and the end of temp */
static inline void mat4_copy_temp(struct Mat4 *dst, struct Mat4 *temp)
{
    mat4_assign(dst, temp);
    mat4_destruct(temp);
}

struct Mat4 *mat4_mul(struct Mat4 *out, struct Mat4 *lhs, struct Mat4 *rhs);
void mat4_apply_scale(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_rotate_zxy(struct Mat4 *m, s32 angleX, s32 angleY, s32 angleZ);
void mat4_apply_rotate_yxz(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_translate(struct Mat4 *m, s32 x, s32 y, s32 z);

#endif /* GUARD_MATH_MATRIX_H */
