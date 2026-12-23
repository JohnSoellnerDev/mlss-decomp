/* agbcc: -fno-builtin */
/* 4x4 matrices: product, scaling, turning and moving. */

#include "global.h"
#include "math/matrix.h"
#include "system/ram_routines.h"

/* The constructor with 16 numbers */
static inline void mat4_build(struct Mat4 *r, s32 m0, s32 m1, s32 m2, s32 m3, s32 m4, s32 m5, s32 m6, s32 m7,
                              s32 m8, s32 m9, s32 m10, s32 m11, s32 m12, s32 m13, s32 m14, s32 m15)
{
    r->vtable = gMat4Class;
    r->m[0] = m0;
    r->m[1] = m1;
    r->m[2] = m2;
    r->m[3] = m3;
    r->m[4] = m4;
    r->m[5] = m5;
    r->m[6] = m6;
    r->m[7] = m7;
    r->m[8] = m8;
    r->m[9] = m9;
    r->m[10] = m10;
    r->m[11] = m11;
    r->m[12] = m12;
    r->m[13] = m13;
    r->m[14] = m14;
    r->m[15] = m15;
}

/* out = lhs * rhs */
struct Mat4 *mat4_mul(struct Mat4 *out, struct Mat4 *lhs, struct Mat4 *rhs)
{
    mat4_build(
        out, lhs->m[0] * rhs->m[0] + lhs->m[1] * rhs->m[4] + lhs->m[2] * rhs->m[8] + lhs->m[3] * rhs->m[12],
        lhs->m[0] * rhs->m[1] + lhs->m[1] * rhs->m[5] + lhs->m[2] * rhs->m[9] + lhs->m[3] * rhs->m[13],
        lhs->m[0] * rhs->m[2] + lhs->m[1] * rhs->m[6] + lhs->m[2] * rhs->m[10] + lhs->m[3] * rhs->m[14],
        lhs->m[0] * rhs->m[3] + lhs->m[1] * rhs->m[7] + lhs->m[2] * rhs->m[11] + lhs->m[3] * rhs->m[15],
        lhs->m[4] * rhs->m[0] + lhs->m[5] * rhs->m[4] + lhs->m[6] * rhs->m[8] + lhs->m[7] * rhs->m[12],
        lhs->m[4] * rhs->m[1] + lhs->m[5] * rhs->m[5] + lhs->m[6] * rhs->m[9] + lhs->m[7] * rhs->m[13],
        lhs->m[4] * rhs->m[2] + lhs->m[5] * rhs->m[6] + lhs->m[6] * rhs->m[10] + lhs->m[7] * rhs->m[14],
        lhs->m[4] * rhs->m[3] + lhs->m[5] * rhs->m[7] + lhs->m[6] * rhs->m[11] + lhs->m[7] * rhs->m[15],
        lhs->m[8] * rhs->m[0] + lhs->m[9] * rhs->m[4] + lhs->m[10] * rhs->m[8] + lhs->m[11] * rhs->m[12],
        lhs->m[8] * rhs->m[1] + lhs->m[9] * rhs->m[5] + lhs->m[10] * rhs->m[9] + lhs->m[11] * rhs->m[13],
        lhs->m[8] * rhs->m[2] + lhs->m[9] * rhs->m[6] + lhs->m[10] * rhs->m[10] + lhs->m[11] * rhs->m[14],
        lhs->m[8] * rhs->m[3] + lhs->m[9] * rhs->m[7] + lhs->m[10] * rhs->m[11] + lhs->m[11] * rhs->m[15],
        lhs->m[12] * rhs->m[0] + lhs->m[13] * rhs->m[4] + lhs->m[14] * rhs->m[8] + lhs->m[15] * rhs->m[12],
        lhs->m[12] * rhs->m[1] + lhs->m[13] * rhs->m[5] + lhs->m[14] * rhs->m[9] + lhs->m[15] * rhs->m[13],
        lhs->m[12] * rhs->m[2] + lhs->m[13] * rhs->m[6] + lhs->m[14] * rhs->m[10] + lhs->m[15] * rhs->m[14],
        lhs->m[12] * rhs->m[3] + lhs->m[13] * rhs->m[7] + lhs->m[14] * rhs->m[11] + lhs->m[15] * rhs->m[15]);
    return out;
}

/* m = m * sc, through a temporary */
static inline void mat4_mul_into(struct Mat4 *m, struct Mat4 *sc)
{
    struct Mat4 out;

    mat4_mul(&out, m, sc);
    mat4_copy_temp(m, &out);
}

/* The rotation builders construct their matrices with mat4_build (defined above mat4_mul). */
#define mat4_set mat4_build

/* Scales m by x, y and z. */
void mat4_apply_scale(struct Mat4 *m, s32 x, s32 y, s32 z)
{
    struct Mat4 scale;
    s32 zero = 0, one = 0x100;

    scale.vtable = gMat4Class;
    scale.m[0] = x;
    scale.m[1] = zero;
    scale.m[2] = zero;
    scale.m[3] = zero;
    scale.m[4] = zero;
    scale.m[5] = y;
    scale.m[6] = zero;
    scale.m[7] = zero;
    scale.m[8] = zero;
    scale.m[9] = zero;
    scale.m[10] = z;
    scale.m[11] = zero;
    scale.m[12] = zero;
    scale.m[13] = zero;
    scale.m[14] = zero;
    scale.m[15] = one;
    mat4_mul_into(m, &scale);
    scale.vtable = gMat4Class;
}

/* Turns m about z, then x, then y. A full turn is 0x100. */
void mat4_apply_rotate_zxy(struct Mat4 *m, s32 angleX, s32 angleY, s32 angleZ)
{
    struct Mat4 rotX;
    struct Mat4 rotY;
    struct Mat4 rotZ;
    struct Mat4 rotZXY;
    struct Mat4 rotZX;
    s32 sinX = gSineTable[angleX & 0xFF] / 0x40;
    s32 cosX = gCosineTable[angleX & 0xFF] / 0x40;
    s32 sinY = gSineTable[angleY & 0xFF] / 0x40;
    s32 cosY = gCosineTable[angleY & 0xFF] / 0x40;
    s32 sinZ = gSineTable[angleZ & 0xFF] / 0x40;
    s32 cosZ = gCosineTable[angleZ & 0xFF] / 0x40;

    mat4_build(&rotX, 0x100, 0, 0, 0, 0, cosX, sinX, 0, 0, -sinX, cosX, 0, 0, 0, 0, 0x100);
    mat4_build(&rotY, cosY, 0, -sinY, 0, 0, 0x100, 0, 0, sinY, 0, cosY, 0, 0, 0, 0, 0x100);
    mat4_build(&rotZ, cosZ, sinZ, 0, 0, -sinZ, cosZ, 0, 0, 0, 0, 0x100, 0, 0, 0, 0, 0x100);
    mat4_mul(&rotZX, &rotZ, &rotX);
    mat4_mul(&rotZXY, &rotZX, &rotY);
    mat4_mul_into(m, &rotZXY);
    rotZXY.vtable = gMat4Class;
    rotZX.vtable = gMat4Class;
    rotZ.vtable = gMat4Class;
    rotY.vtable = gMat4Class;
    rotX.vtable = gMat4Class;
}

/* Turns m about y, then x, then z. */
void mat4_apply_rotate_yxz(struct Mat4 *m, s32 x, s32 y, s32 z)
{
    struct Mat4 rx;
    struct Mat4 ry;
    struct Mat4 rz;
    struct Mat4 ryxz;
    struct Mat4 ryx;
    s32 sinX = gSineTable[x & 0xFF] / 0x40;
    s32 cosX = gCosineTable[x & 0xFF] / 0x40;
    s32 sinY = gSineTable[y & 0xFF] / 0x40;
    s32 cosY = gCosineTable[y & 0xFF] / 0x40;
    s32 sinZ = gSineTable[z & 0xFF] / 0x40;
    s32 cosZ = gCosineTable[z & 0xFF] / 0x40;

    mat4_set(&rx, 0x100, 0, 0, 0, 0, cosX, sinX, 0, 0, -sinX, cosX, 0, 0, 0, 0, 0x100);
    mat4_set(&ry, cosY, 0, -sinY, 0, 0, 0x100, 0, 0, sinY, 0, cosY, 0, 0, 0, 0, 0x100);
    mat4_set(&rz, cosZ, sinZ, 0, 0, -sinZ, cosZ, 0, 0, 0, 0, 0x100, 0, 0, 0, 0, 0x100);
    mat4_mul(&ryx, &ry, &rx);
    mat4_mul(&ryxz, &ryx, &rz);
    mat4_mul_into(m, &ryxz);
    ryxz.vtable = gMat4Class;
    ryx.vtable = gMat4Class;
    rz.vtable = gMat4Class;
    ry.vtable = gMat4Class;
    rx.vtable = gMat4Class;
}

/* Moves m by (x, y, z). */
void mat4_apply_translate(struct Mat4 *m, s32 x, s32 y, s32 z)
{
    struct Mat4 translate;
    s32 one = 0x100, zero = 0;

    translate.vtable = gMat4Class;
    translate.m[0] = one;
    translate.m[1] = zero;
    translate.m[2] = zero;
    translate.m[3] = zero;
    translate.m[4] = zero;
    translate.m[5] = one;
    translate.m[6] = zero;
    translate.m[7] = zero;
    translate.m[8] = zero;
    translate.m[9] = zero;
    translate.m[10] = one;
    translate.m[11] = zero;
    translate.m[12] = x;
    translate.m[13] = y;
    translate.m[14] = z;
    translate.m[15] = one;
    mat4_mul_into(m, &translate);
    translate.vtable = gMat4Class;
}
