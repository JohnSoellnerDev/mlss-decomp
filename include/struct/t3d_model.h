#ifndef GUARD_STRUCT_T3D_MODEL_H
#define GUARD_STRUCT_T3D_MODEL_H

#include "global.h"
#include "struct/mat4.h"

struct T3dModel
{
    struct T3dC *unk0;
    struct T3dL *unk4;
    s32 unk8;
    struct T3dNode *unkC;
    struct Mat4 unk10;
};

#endif // GUARD_STRUCT_T3D_MODEL_H
