#ifndef GUARD_STRUCT_T3D_NODE_H
#define GUARD_STRUCT_T3D_NODE_H

#include "global.h"
#include "struct/vec3.h"
#include "struct/mat4.h"

/* A node of the T3d tree: child8 is the first child, child4 the next sibling; prev0 is the parent
 * (the first child's and every later sibling's alike). */
struct T3dNode
{
    struct T3dNode *prev0;
    struct T3dNode *child4;
    struct T3dNode *child8;
    struct Vec3 scale;
    struct Vec3 rot;
    struct Vec3 pos;
    struct Mat4 local;
    struct Mat4 world;
    s32 vertexCount;
    struct T3dVertex *vertices;
    s32 faceCount;
    struct T3dFace *faces;
};

#endif // GUARD_STRUCT_T3D_NODE_H
