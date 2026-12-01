#ifndef GUARD_T3D_H
#define GUARD_T3D_H

struct Vec3
{
    s32 x;
    s32 y;
    s32 z;
    u8 filler0C[4];
    const void *cb10;
};

struct Mat4
{
    s32 m[16];
    const void *cb40;
};

struct T3dVertex;
struct T3dFace;
struct T3dF;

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

struct T3dL
{
    u8 filler0[4];
    struct Vec3 unk4;
    struct Vec3 unk18;
    struct Vec3 unk2C;
    struct Mat4 unk40;
};

struct T3dC
{
    u8 filler0[8];
    struct Vec3 unk8;
    struct Vec3 unk1C;
    struct Vec3 unk30;
    struct Vec3 unk44;
    struct Mat4 unk58;
};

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

struct T3dF
{
    s32 unk0;
    s32 unk4;
    s32 count8;
    struct T3dNode *root;
    u8 filler10[0x10];
    struct Vec3 unk20;
    struct Vec3 unk34;
    struct Mat4 unk48;
    struct Mat4 unk8C;
    s32 unkD0;
    struct T3dVertex *unkD4;
    s32 unkD8;
    struct T3dFace *unkDC;
};

struct T3dModel
{
    struct T3dC *unk0;
    struct T3dL *unk4;
    s32 unk8;
    struct T3dNode *unkC;
    struct Mat4 unk10;
};

#endif // GUARD_T3D_H
