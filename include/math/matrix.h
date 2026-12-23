#ifndef GUARD_MATH_MATRIX_H
#define GUARD_MATH_MATRIX_H

#include "global.h"

/* Matrix and vector math, plus the 3D transform nodes and model. All numbers are 8.8 fixed point; the classes
 * were C++ ones with a vtable each. */

struct Vector
{
    s32 x;
    s32 y;
    s32 z;
    u8 fillerC[0x10 - 0xC];
    const void *vtable;
};

struct Mat4
{
    s32 m[16]; /* row by row */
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

struct Mat4 *mat4_mul(struct Mat4 *out, struct Mat4 *lhs, struct Mat4 *rhs);
void mat4_apply_scale(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_rotate_zxy(struct Mat4 *m, s32 angleX, s32 angleY, s32 angleZ);
void mat4_apply_rotate_yxz(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_translate(struct Mat4 *m, s32 x, s32 y, s32 z);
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
void mat4_set_identity(struct Mat4 *mat);
void mat4_translate_v(struct Mat4 *m, struct Vector *v);
void mat4_rotate_yxz_v(struct Mat4 *m, struct Vector *v);
void mat4_rotate_zxy_v(struct Mat4 *m, struct Vector *v);
void mat4_scale_v(struct Mat4 *m, struct Vector *v);
struct Mat4 *mat4_mul_by(struct Mat4 *lhs, struct Mat4 *rhs);
struct Mat4 *mat4_add(struct Mat4 *dst, struct Mat4 *a, struct Mat4 *b);
void mat4_copy(struct Mat4 *dst, struct Mat4 *src);
void mat4_destroy(struct Mat4 *obj, u32 flags);
struct Mat4 *mat4_new(struct Mat4 *m, s32 e0, s32 e1, s32 e2, s32 e3, s32 e4, s32 e5, s32 e6, s32 e7, s32 e8,
                      s32 e9, s32 e10, s32 e11, s32 e12, s32 e13, s32 e14, s32 e15);
void mat4_new_copy(struct Mat4 *dst, struct Mat4 *src);
struct Mat4 *mat4_new_identity(struct Mat4 *m);
struct Vector *vector_transform_to(struct Vector *dst, struct Vector *v, struct Mat4 *m);
struct Vector *vector_transform(struct Vector *point, struct Mat4 *matrix);
void vector_normalize(struct Vector *v);
s32 vector_length(struct Vector *v);
struct Vector *vector_cross(struct Vector *v, struct Vector *other);
struct Vector *vector_cross_to_2(struct Vector *dst, struct Vector *a, struct Vector *b);
s32 vector_dot(struct Vector *a, struct Vector *b);
void vector_zero(struct Vector *v);
struct Vector *vector_scale(struct Vector *v, s32 scale);
struct Vector *vector_scale_to(struct Vector *dst, struct Vector *src, s32 scale);
struct Vector *vector_cross_2(struct Vector *a, struct Vector *b);
struct Vector *vector_cross_to(struct Vector *dst, struct Vector *a, struct Vector *b);
struct Vector *vector_negate_to(struct Vector *dst, struct Vector *src);
void vector_sub(struct Vector *a, struct Vector *b);
struct Vector *vector_sub_to(struct Vector *dst, struct Vector *a, struct Vector *b);
void vector_add(struct Vector *dst, struct Vector *src);
struct Vector *vector_add_to(struct Vector *dst, struct Vector *a, struct Vector *b);
void vector_copy(struct Vector *dst, struct Vector *src);
void vector_destroy(struct Vector *obj, u32 flags);
struct Vector *vector_new_copy(struct Vector *dst, struct Vector *src);
struct Vector *vector_new(struct Vector *v, s32 x, s32 y, s32 z);
struct Vector *vector_new_zero(struct Vector *v);

#endif /* GUARD_MATH_MATRIX_H */
