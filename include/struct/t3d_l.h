#ifndef GUARD_STRUCT_T3D_L_H
#define GUARD_STRUCT_T3D_L_H

#include "global.h"
#include "struct/vec3.h"
#include "struct/mat4.h"

struct T3dL
{
    u8 filler0[0x4 - 0x0];
    struct Vec3 unk4;
    struct Vec3 unk18;
    struct Vec3 unk2C;
    struct Mat4 unk40;
};

#endif // GUARD_STRUCT_T3D_L_H
