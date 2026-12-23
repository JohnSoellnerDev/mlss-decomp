/* 4x4 matrices: product, scaling, turning and moving. */

#include "global.h"
#include "math/matrix.h"
#include "system/ram_routines.h"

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

/* m = m * by, through a temporary */
static inline void mat4_mul_into(struct Mat4 *m, struct Mat4 *by)
{
    struct Mat4 out;

    mat4_mul(&out, m, by);
    mat4_copy_temp(m, &out);
}

/* Scales m by x, y and z. */
void mat4_apply_scale(struct Mat4 *m, s32 x, s32 y, s32 z)
{
    struct Mat4 scale;

    mat4_build(&scale, x, 0, 0, 0, 0, y, 0, 0, 0, 0, z, 0, 0, 0, 0, 0x100);
    mat4_mul_into(m, &scale);
    mat4_destruct(&scale);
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
    mat4_destruct(&rotZXY);
    mat4_destruct(&rotZX);
    mat4_destruct(&rotZ);
    mat4_destruct(&rotY);
    mat4_destruct(&rotX);
}

/* Turns m about y, then x, then z. */
void mat4_apply_rotate_yxz(struct Mat4 *m, s32 x, s32 y, s32 z)
{
    struct Mat4 rotX;
    struct Mat4 rotY;
    struct Mat4 rotZ;
    struct Mat4 rotYXZ;
    struct Mat4 rotYX;
    s32 sinX = gSineTable[x & 0xFF] / 0x40;
    s32 cosX = gCosineTable[x & 0xFF] / 0x40;
    s32 sinY = gSineTable[y & 0xFF] / 0x40;
    s32 cosY = gCosineTable[y & 0xFF] / 0x40;
    s32 sinZ = gSineTable[z & 0xFF] / 0x40;
    s32 cosZ = gCosineTable[z & 0xFF] / 0x40;

    mat4_build(&rotX, 0x100, 0, 0, 0, 0, cosX, sinX, 0, 0, -sinX, cosX, 0, 0, 0, 0, 0x100);
    mat4_build(&rotY, cosY, 0, -sinY, 0, 0, 0x100, 0, 0, sinY, 0, cosY, 0, 0, 0, 0, 0x100);
    mat4_build(&rotZ, cosZ, sinZ, 0, 0, -sinZ, cosZ, 0, 0, 0, 0, 0x100, 0, 0, 0, 0, 0x100);
    mat4_mul(&rotYX, &rotY, &rotX);
    mat4_mul(&rotYXZ, &rotYX, &rotZ);
    mat4_mul_into(m, &rotYXZ);
    mat4_destruct(&rotYXZ);
    mat4_destruct(&rotYX);
    mat4_destruct(&rotZ);
    mat4_destruct(&rotY);
    mat4_destruct(&rotX);
}

/* Moves m by (x, y, z). */
void mat4_apply_translate(struct Mat4 *m, s32 x, s32 y, s32 z)
{
    struct Mat4 translate;

    mat4_build(&translate, 0x100, 0, 0, 0, 0, 0x100, 0, 0, 0, 0, 0x100, 0, x, y, z, 0x100);
    mat4_mul_into(m, &translate);
    mat4_destruct(&translate);
}
