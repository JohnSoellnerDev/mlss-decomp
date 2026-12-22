#ifndef GUARD_MATH_MATRIX_H
#define GUARD_MATH_MATRIX_H

#include "global.h"

/* Matrix and vector math, plus the 3D transform nodes and model. All numbers are 8.8 fixed point; the classes
 * were C++ ones with a vtable each. */

struct Vec3Obj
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
    struct Vec3Obj pos;
    struct Vec3Obj normal; /* the mean of its faces' normals */
    s32 screenX;
    s32 screenY;
    s32 faceCount; /* faces that share the vertex */
};

#define T3D_FACE_HIDDEN 0x10 /* T3dFace.flags: behind the camera or seen from behind */

struct T3dFace
{
    u32 flags;
    u16 idx[3]; /* its vertices */
    u16 unkA;
    s32 depth;
    struct Vec3Obj normal;
};

/* A node of the tree that makes up a 3D model */
struct T3dNode
{
    struct T3dNode *parent;
    struct T3dNode *next; /* sibling */
    struct T3dNode *child; /* the first one */
    struct Vec3Obj scale;
    struct Vec3Obj rot;
    struct Vec3Obj pos;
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
    struct Vec3Obj vecs[4];
    struct Mat4 matrix; /* of the view */
};

struct T3dLight
{
    u8 filler0[0x4 - 0x0];
    struct Vec3Obj vecs[3];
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
struct T3dNode *t3d_f_init(struct T3dNode *node);
void t3d_node_free(struct T3dNode *node, u32 flags);
void t3d_load_nodes(struct T3dNode *node, s32 nVerts, u32 *verts, s32 nFaces, u16 *const volatile *faces);
void t3d_node_update(struct T3dNode *node, struct Mat4 *m);
struct T3dModel *t3d_model_new(struct T3dModel *model);
void t3d_model_free(struct T3dModel *model, u32 flags);
void t3d_model_update(struct T3dModel *model);
void t3d_f_walk(struct T3dModel *model);
void t3d_f_append_node(struct T3dModel *model, struct T3dNode *node);
void appear_callback_noop(void);
void t3d_l_release(struct T3dLight *obj, u32 flags);
struct T3dLight *t3d_l_init(struct T3dLight *obj);
void t3d_c_free(void);
void t3d_c_release(struct T3dCamera *obj, u32 flags);
struct T3dCamera *t3d_c_init(struct T3dCamera *t3dc);
void tree_walk_children(struct T3dNode *node);
void mat4_set_identity(struct Mat4 *mat);
void mat4_translate_v(struct Mat4 *m, struct Vec3Obj *v);
void mat4_rotate_yxz_v(struct Mat4 *m, struct Vec3Obj *v);
void mat4_rotate_zxy_v(struct Mat4 *m, struct Vec3Obj *v);
void mat4_scale_v(struct Mat4 *m, struct Vec3Obj *v);
struct Mat4 *mat4_mul_inplace(struct Mat4 *lhs, struct Mat4 *rhs);
struct Mat4 *mat4_add(struct Mat4 *dst, struct Mat4 *a, struct Mat4 *b);
void mat4_copy(struct Mat4 *dst, struct Mat4 *src);
void obj_callback_40_free(struct Mat4 *obj, u32 flags);
struct Mat4 *mat4_init_words(struct Mat4 *m, s32 e0, s32 e1, s32 e2, s32 e3, s32 e4, s32 e5, s32 e6, s32 e7,
                             s32 e8, s32 e9, s32 e10, s32 e11, s32 e12, s32 e13, s32 e14, s32 e15);
void mat4_clone(struct Mat4 *dst, struct Mat4 *src);
struct Mat4 *mat4_new_identity(struct Mat4 *m);
struct Vec3Obj *vec3_xform_to(struct Vec3Obj *dst, struct Vec3Obj *v, struct Mat4 *m);
struct Vec3Obj *vec3_xform_inplace(struct Vec3Obj *point, struct Mat4 *matrix);
void vec3_normalize_q24(struct Vec3Obj *v);
s32 vec3_length(struct Vec3Obj *v);
struct Vec3Obj *vec3_cross_self(struct Vec3Obj *v, struct Vec3Obj *other);
struct Vec3Obj *vec3_cross_2(struct Vec3Obj *dst, struct Vec3Obj *a, struct Vec3Obj *b);
s32 vec3_dot(struct Vec3Obj *a, struct Vec3Obj *b);
void vec3_zero(struct Vec3Obj *v);
struct Vec3Obj *vec3_scale_q8(struct Vec3Obj *v, s32 scale);
struct Vec3Obj *vec3_scale(struct Vec3Obj *dst, struct Vec3Obj *src, s32 scale);
struct Vec3Obj *vec3_cross_self_2(struct Vec3Obj *a, struct Vec3Obj *b);
struct Vec3Obj *vec3_cross(struct Vec3Obj *dst, struct Vec3Obj *a, struct Vec3Obj *b);
struct Vec3Obj *vec3_neg_to(struct Vec3Obj *dst, struct Vec3Obj *src);
void vec3_sub_self(struct Vec3Obj *a, struct Vec3Obj *b);
struct Vec3Obj *vec3_sub_to(struct Vec3Obj *dst, struct Vec3Obj *a, struct Vec3Obj *b);
void vec3_add_self(struct Vec3Obj *dst, struct Vec3Obj *src);
struct Vec3Obj *vec3_add_to_classed(struct Vec3Obj *dst, struct Vec3Obj *a, struct Vec3Obj *b);
void vec3_copy(struct Vec3Obj *dst, struct Vec3Obj *src);
void obj_callback_10_free(struct Vec3Obj *obj, u32 flags);
struct Vec3Obj *vec3_clone(struct Vec3Obj *dst, struct Vec3Obj *src);
struct Vec3Obj *vec3_init(struct Vec3Obj *v, s32 x, s32 y, s32 z);
struct Vec3Obj *vec3_init_zero(struct Vec3Obj *v);

#endif /* GUARD_MATH_MATRIX_H */
