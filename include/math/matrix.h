#ifndef GUARD_MATH_MATRIX_H
#define GUARD_MATH_MATRIX_H

#include "global.h"

extern const u8 gMat4Class[];

struct Mat4
{
    s32 m[16]; /* row by row */
    const void *vtable;
};

/* m = p, and the end of the temporary p */
static inline void mat4_copy_temp(struct Mat4 *m, struct Mat4 *p)
{
    m->m[0] = p->m[0];
    m->m[1] = p->m[1];
    m->m[2] = p->m[2];
    m->m[3] = p->m[3];
    m->m[4] = p->m[4];
    m->m[5] = p->m[5];
    m->m[6] = p->m[6];
    m->m[7] = p->m[7];
    m->m[8] = p->m[8];
    m->m[9] = p->m[9];
    m->m[10] = p->m[10];
    m->m[11] = p->m[11];
    m->m[12] = p->m[12];
    m->m[13] = p->m[13];
    m->m[14] = p->m[14];
    m->m[15] = p->m[15];
    p->vtable = gMat4Class;
}

extern const u8 gVectorClass[];

struct Mat4 *mat4_mul(struct Mat4 *out, struct Mat4 *lhs, struct Mat4 *rhs);
void mat4_apply_scale(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_rotate_zxy(struct Mat4 *m, s32 angleX, s32 angleY, s32 angleZ);
void mat4_apply_rotate_yxz(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_translate(struct Mat4 *m, s32 x, s32 y, s32 z);

#endif /* GUARD_MATH_MATRIX_H */
