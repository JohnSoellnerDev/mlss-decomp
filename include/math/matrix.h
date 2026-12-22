#ifndef GUARD_MATH_MATRIX_H
#define GUARD_MATH_MATRIX_H

#include "global.h"

struct Mat4;
struct T3dC;
struct T3dF;
struct T3dL;
struct T3dModel;
struct T3dNode;
struct Vec3;

/* Matrix and vector math, plus the 3D transform nodes and model. */

struct Mat4 *mat4_mul(struct Mat4 *out, struct Mat4 *lhs, struct Mat4 *rhs);
void mat4_apply_scale(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_rotate_zxy(struct Mat4 *m, s32 angleX, s32 angleY, s32 angleZ);
void mat4_apply_rotate_yxz(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_translate(struct Mat4 *m, s32 x, s32 y, s32 z);
struct T3dF *t3d_f_init(struct T3dF *f);
void t3d_node_free(struct T3dNode *node, u32 flags);
void t3d_load_nodes(struct T3dF *f, s32 nVerts, u32 *verts, s32 nFaces, u16 *const volatile *faces);
void t3d_node_update(struct T3dNode *node, struct Mat4 *m);
struct T3dModel *t3d_model_new(struct T3dModel *model);
void t3d_model_free(struct T3dModel *model, u32 flags);
void t3d_model_update(struct T3dModel *model);
void t3d_f_walk(struct T3dF *t3d);
void t3d_f_append_node(struct T3dF *f, struct T3dNode *node);
void appear_callback_noop(void);
void t3d_l_release(struct T3dL *obj, u32 flags);
struct T3dL *t3d_l_init(struct T3dL *obj);
void t3d_c_free(void);
void t3d_c_release(struct T3dC *obj, u32 flags);
struct T3dC *t3d_c_init(struct T3dC *t3dc);
void tree_walk_children(struct T3dNode *node);
void mat4_set_identity(struct Mat4 *mat);
void mat4_translate_v(struct Mat4 *m, struct Vec3 *v);
void mat4_rotate_yxz_v(struct Mat4 *m, struct Vec3 *v);
void mat4_rotate_zxy_v(struct Mat4 *m, struct Vec3 *v);
void mat4_scale_v(struct Mat4 *m, struct Vec3 *v);
struct Mat4 *mat4_mul_inplace(struct Mat4 *lhs, struct Mat4 *rhs);
struct Mat4 *mat4_add(struct Mat4 *dst, struct Mat4 *a, struct Mat4 *b);
void mat4_copy(struct Mat4 *dst, struct Mat4 *src);
void obj_callback_40_free(struct Mat4 *obj, u32 flags);
struct Mat4 *mat4_init_words(struct Mat4 *m, s32 e0, s32 e1, s32 e2, s32 e3, s32 e4, s32 e5, s32 e6, s32 e7,
                             s32 e8, s32 e9, s32 e10, s32 e11, s32 e12, s32 e13, s32 e14, s32 e15);
void mat4_clone(struct Mat4 *dst, struct Mat4 *src);
struct Mat4 *mat4_new_identity(struct Mat4 *m);
struct Vec3 *vec3_xform_to(struct Vec3 *dst, struct Vec3 *v, struct Mat4 *m);
struct Vec3 *vec3_xform_inplace(struct Vec3 *point, struct Mat4 *matrix);
void vec3_normalize_q24(struct Vec3 *v);
s32 vec3_length(struct Vec3 *v);
struct Vec3 *vec3_cross_self(struct Vec3 *v, struct Vec3 *other);
struct Vec3 *vec3_cross_2(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b);
s32 vec3_dot(struct Vec3 *a, struct Vec3 *b);
void vec3_zero(struct Vec3 *v);
struct Vec3 *vec3_scale_q8(struct Vec3 *v, s32 scale);
struct Vec3 *vec3_scale(struct Vec3 *dst, struct Vec3 *src, s32 scale);
struct Vec3 *vec3_cross_self_2(struct Vec3 *a, struct Vec3 *b);
struct Vec3 *vec3_cross(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b);
struct Vec3 *vec3_neg_to(struct Vec3 *dst, struct Vec3 *src);
void vec3_sub_self(struct Vec3 *a, struct Vec3 *b);
struct Vec3 *vec3_sub_to(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b);
void vec3_add_self(struct Vec3 *dst, struct Vec3 *src);
struct Vec3 *vec3_add_to_classed(struct Vec3 *dst, struct Vec3 *a, struct Vec3 *b);
void vec3_copy(struct Vec3 *dst, struct Vec3 *src);
void obj_callback_10_free(struct Vec3 *obj, u32 flags);
struct Vec3 *vec3_clone(struct Vec3 *dst, struct Vec3 *src);
struct Vec3 *vec3_init(struct Vec3 *v, s32 x, s32 y, s32 z);
struct Vec3 *vec3_init_zero(struct Vec3 *v);

#endif /* GUARD_MATH_MATRIX_H */
