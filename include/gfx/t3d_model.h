#ifndef GUARD_GFX_T3D_MODEL_H
#define GUARD_GFX_T3D_MODEL_H

#include "global.h"
#include "math/matrix.h"

struct Vector
{
    s32 x;
    s32 y;
    s32 z;
    u8 fillerC[0x10 - 0xC];
    const void *vtable;
};

struct T3dVertex
{
    struct Vector pos;
    struct Vector normal; /* the mean of its faces' normals */
    s32 screenX;
    s32 screenY;
    s32 faceCount; /* faces that share the vertex */
};

#define T3D_FACE_HIDDEN 0x10 /* T3dFace.flags: behind the camera or seen from behind */

struct T3dFace
{
    u32 flags;
    u16 idx[3]; /* its vertices */
    u16 extra; /* the fourth number of its data; nothing reads it */
    s32 depth;
    struct Vector normal;
};

/* A node of the tree that makes up a 3D model */
struct T3dNode
{
    struct T3dNode *parent;
    struct T3dNode *next; /* sibling */
    struct T3dNode *child; /* the first one */
    struct Vector scale;
    struct Vector rot;
    struct Vector pos;
    struct Mat4 local;
    struct Mat4 world;
    s32 vertexCount;
    struct T3dVertex *vertices;
    s32 faceCount;
    struct T3dFace *faces;
};

/* The camera and the light are only made and freed, nothing sets their vectors. */
struct T3dCamera
{
    u8 filler0[0x8 - 0x0];
    struct Vector vecs[4];
    struct Mat4 matrix; /* of the view */
};

struct T3dLight
{
    u8 filler0[0x4 - 0x0];
    struct Vector vecs[3];
    struct Mat4 matrix;
};

struct T3dModel
{
    struct T3dCamera *camera;
    struct T3dLight *light;
    s32 nodeCount;
    struct T3dNode *root;
    struct Mat4 matrix;
};

struct T3dNode *t3d_node_init(struct T3dNode *node);
void t3d_node_free(struct T3dNode *node, u32 flags);
void t3d_load_nodes(struct T3dNode *node, s32 nVerts, u32 *verts, s32 nFaces, u16 *const volatile *faces);
void t3d_node_update(struct T3dNode *node, struct Mat4 *m);
struct T3dModel *t3d_model_new(struct T3dModel *model);
void t3d_model_free(struct T3dModel *model, u32 flags);
void t3d_model_update(struct T3dModel *model);
void t3d_model_walk(struct T3dModel *model);
void t3d_model_add_node(struct T3dModel *model, struct T3dNode *node);
void t3d_light_free(void);
void t3d_light_destroy(struct T3dLight *obj, u32 flags);
struct T3dLight *t3d_light_init(struct T3dLight *obj);
void t3d_camera_free(void);
void t3d_camera_destroy(struct T3dCamera *obj, u32 flags);
struct T3dCamera *t3d_camera_init(struct T3dCamera *t3dc);
void t3d_node_walk(struct T3dNode *node);

#endif /* GUARD_GFX_T3D_MODEL_H */
