#ifndef GUARD_STRUCT_T3D_F_H
#define GUARD_STRUCT_T3D_F_H

#include "global.h"
#include "struct/vec3.h"
#include "struct/mat4.h"

struct T3dF
{
    s32 unk0;
    s32 unk4;
    s32 count8;
    struct T3dNode *root;
    u8 filler10[0x20 - 0x10];
    struct Vec3 unk20;
    struct Vec3 unk34;
    struct Mat4 unk48;
    struct Mat4 unk8C;
    s32 unkD0;
    struct T3dVertex *unkD4;
    s32 unkD8;
    struct T3dFace *unkDC;
};

#endif // GUARD_STRUCT_T3D_F_H
