#ifndef GUARD_STRUCT_T3D_C_H
#define GUARD_STRUCT_T3D_C_H

#include "global.h"
#include "struct/vec3.h"
#include "struct/mat4.h"

struct T3dC
{
    u8 filler0[0x8 - 0x0];
    struct Vec3 unk8;
    struct Vec3 unk1C;
    struct Vec3 unk30;
    struct Vec3 unk44;
    struct Mat4 unk58;
};

#endif // GUARD_STRUCT_T3D_C_H
