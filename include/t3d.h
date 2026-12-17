#ifndef GUARD_T3D_H
#define GUARD_T3D_H

#include "struct/vec3.h"
#include "struct/mat4.h"
#include "struct/t3d_node.h"
#include "struct/t3d_l.h"
#include "struct/t3d_c.h"
#include "struct/t3d_f.h"
#include "struct/t3d_model.h"

struct T3dVertex;
struct T3dFace;
struct T3dF;

struct T3dVertex
{
    struct Vec3 pos;
    struct Vec3 unk14;
    s32 screenX;
    s32 screenY;
    s32 faceCount; /* faces sharing the vertex (t3d_load_nodes averages unk14 over them) */
};

struct T3dFace
{
    u32 flags;
    u16 idx[3];
    u16 unkA;
    s32 depth;
    struct Vec3 unk10;
};

#endif // GUARD_T3D_H
