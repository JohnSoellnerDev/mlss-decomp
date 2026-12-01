#include "global.h"
#include "ram_routines.h"
#include "t3d.h"

struct TaskObj
{
    u8 filler0[0x14];
    void *owner14;
    const void *cb18;
};

struct Fade
{
    u8 filler0[0x18];
    const void *cb18;
    u8 unk1C;
    u8 filler1D[7];
    struct TaskObj *unk24;
    u8 unk28;
    u8 filler29;
    u16 unk2A;
    u16 unk2C;
    u16 unk2E;
};

extern const u8 gAppearCallback10Class[];
extern const u8 gAppearCallback40Class[];
extern const u8 gHeapTagT3dc[];
extern const u8 gHeapTagT3dl[];
extern const u8 gHeapTagT3df[];

void heap_free_b(void *p);
void mat4_mul(struct Mat4 *out, struct Mat4 *a, struct Mat4 *b);
void mat4_apply_translate(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_rotate_yxz(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_rotate_zxy(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_scale(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_set_identity(struct Mat4 *m);
void vec3_zero(struct Vec3 *v);
void tree_walk_children(struct T3dNode *node);
void t3d_node_free(struct T3dNode *node, u32 flags);
struct T3dF *t3d_f_init(struct T3dF *f);
void t3d_node_update(struct T3dNode *node, struct Mat4 *m);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);

/* Constructs a T3dModel in place: identity base matrix, plus a freshly allocated
 * T3dC and T3dL (vectors zeroed, matrices identity) and a T3dF node tree. */
struct T3dModel *t3d_model_new(struct T3dModel *model)
{
    struct Mat4 *modelMat = &model->unk10;
    struct T3dC *t3dc;
    struct T3dL *t3dl;
    struct Vec3 *vec;
    struct Mat4 *t3dcMat;
    struct Mat4 *t3dlMat;

    modelMat->cb40 = gAppearCallback40Class;
    mat4_set_identity(modelMat);

    t3dc = heap_alloc2(sizeof(struct T3dC), 1, gHeapTagT3dc, 0);
    vec = &t3dc->unk8;
    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &t3dc->unk1C;
    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &t3dc->unk30;
    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &t3dc->unk44;
    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    t3dcMat = &t3dc->unk58;
    t3dcMat->cb40 = gAppearCallback40Class;
    mat4_set_identity(t3dcMat);
    model->unk0 = t3dc;

    t3dl = heap_alloc2(sizeof(struct T3dL), 1, gHeapTagT3dl, 0);
    vec = &t3dl->unk4;
    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &t3dl->unk18;
    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &t3dl->unk2C;
    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    t3dlMat = &t3dl->unk40;
    t3dlMat->cb40 = gAppearCallback40Class;
    mat4_set_identity(t3dlMat);
    model->unk4 = t3dl;

    model->unk8 = 0;
    model->unkC = (struct T3dNode *)t3d_f_init(heap_alloc2(sizeof(struct T3dF), 1, gHeapTagT3df, 0));
    return model;
}
/* Frees a T3dModel's T3dC, T3dL and node tree, resetting each pointer to NULL. The model
 * itself is freed too when bit 0 of flags is set. */
void t3d_model_free(struct T3dModel *model, u32 flags)
{
    struct T3dC *t3dc = model->unk0;
    struct T3dL *t3dl;

    if (t3dc != 0)
    {
        struct Mat4 *t3dcMat = &t3dc->unk58;

        t3dcMat->cb40 = gAppearCallback40Class;
        t3dc->unk44.cb10 = gAppearCallback10Class;
        t3dc->unk30.cb10 = gAppearCallback10Class;
        t3dc->unk1C.cb10 = gAppearCallback10Class;
        t3dc->unk8.cb10 = gAppearCallback10Class;
        heap_free_b(t3dc);
        model->unk0 = 0;
    }
    t3dl = model->unk4;
    if (t3dl != 0)
    {
        struct Mat4 *t3dlMat = &t3dl->unk40;

        t3dlMat->cb40 = gAppearCallback40Class;
        t3dl->unk2C.cb10 = gAppearCallback10Class;
        t3dl->unk18.cb10 = gAppearCallback10Class;
        t3dl->unk4.cb10 = gAppearCallback10Class;
        heap_free_b(t3dl);
        model->unk4 = 0;
    }
    if (model->unkC != 0)
    {
        t3d_node_free(model->unkC, 3);
        model->unk8 = 0;
        model->unkC = 0;
    }
    model->unk10.cb40 = gAppearCallback40Class;
    if (flags & 1)
        heap_free_b(model);
}

/* Updates the model's node tree (unkC) with a base matrix: the T3dC's matrix when the model has
 * one, the identity otherwise. */
void t3d_model_update(struct T3dModel *model)
{
    struct Mat4 base;
    struct Mat4 *src;

    base.cb40 = gAppearCallback40Class;
    mat4_set_identity(&base);
    base.m[0] = 0x100;
    base.m[1] = 0;
    base.m[2] = 0;
    base.m[3] = 0;
    base.m[4] = 0;
    base.m[5] = 0x100;
    base.m[6] = 0;
    base.m[7] = 0;
    base.m[8] = 0;
    base.m[9] = 0;
    base.m[10] = 0x100;
    base.m[11] = 0;
    base.m[12] = 0;
    base.m[13] = 0;
    base.m[14] = 0;
    base.m[15] = 0x100;
    if (model->unk0 != NULL)
    {
        src = &model->unk0->unk58;
        base.m[0] = src->m[0];
        base.m[1] = src->m[1];
        base.m[2] = src->m[2];
        base.m[3] = src->m[3];
        base.m[4] = src->m[4];
        base.m[5] = src->m[5];
        base.m[6] = src->m[6];
        base.m[7] = src->m[7];
        base.m[8] = src->m[8];
        base.m[9] = src->m[9];
        base.m[10] = src->m[10];
        base.m[11] = src->m[11];
        base.m[12] = src->m[12];
        base.m[13] = src->m[13];
        base.m[14] = src->m[14];
        base.m[15] = src->m[15];
    }
    if (model->unkC != NULL)
        t3d_node_update(model->unkC, &base);
    base.cb40 = gAppearCallback40Class;
}

/* Walks the nodes hanging off the T3d root: the root's next sibling (child4) and its first child (child8) subtrees. */
void t3d_f_walk(struct T3dF *t3d)
{
    struct T3dNode *node = t3d->root;

    if (node != 0)
    {
        if (node->child4 != 0)
            tree_walk_children(node->child4);
        if (node->child8 != 0)
            tree_walk_children(node->child8);
    }
}

/* Adds node as the last child of the tree's root (or as the root when the tree is empty) and counts it. */
void t3d_f_append_node(struct T3dF *f, struct T3dNode *node)
{
    struct T3dNode *root = f->root;

    if (root == 0)
    {
        f->root = node;
        node->prev0 = root;
    }
    else
    {
        struct T3dNode *cur = root->child8;

        if (cur == 0)
        {
            root->child8 = node;
            f->root->child8->prev0 = f->root;
        }
        else
        {
            if (cur->child4 != 0)
            {
                do
                    cur = cur->child4;
                while (cur->child4 != 0);
            }
            cur->child4 = node;
            node->prev0 = cur->prev0;
        }
    }
    f->count8++;
}

/* Empty callback: does nothing. */
void sub_08136C38(void)
{
}

/* Releases a T3dL: its matrix and three vectors get the appear callback classes back, and the node
 * itself is freed when bit 0 of flags is set. */
void t3d_l_release(struct T3dL *obj, u32 flags)
{
    struct Mat4 *matrix = &obj->unk40;

    matrix->cb40 = gAppearCallback40Class;
    obj->unk2C.cb10 = gAppearCallback10Class;
    obj->unk18.cb10 = gAppearCallback10Class;
    obj->unk4.cb10 = gAppearCallback10Class;
    if (flags & 1)
        heap_free_b(obj);
}

/* Initialises a T3d "L" node: three zeroed vectors (each tagged with gAppearCallback10Class) and an
 * identity matrix (tagged with gAppearCallback40Class). Returns obj. */
struct T3dL *t3d_l_init(struct T3dL *obj)
{
    struct Vec3 *vec = &obj->unk4;

    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &obj->unk18;
    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &obj->unk2C;
    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    {
        struct Mat4 *mat = &obj->unk40;

        mat->cb40 = gAppearCallback40Class;
        mat4_set_identity(mat);
    }
    return obj;
}

/* Nothing to free: a T3dC keeps its matrix and vectors inline, so this does nothing. */
void t3d_c_free(void)
{
}

/* Resets a T3dC's callback class pointers (its matrix and four vectors) to the defaults, and
 * frees the object too when bit 0 of flags is set. */
void t3d_c_release(struct T3dC *obj, u32 flags)
{
    struct Mat4 *t3dcMat = &obj->unk58;

    t3dcMat->cb40 = gAppearCallback40Class;
    obj->unk44.cb10 = gAppearCallback10Class;
    obj->unk30.cb10 = gAppearCallback10Class;
    obj->unk1C.cb10 = gAppearCallback10Class;
    obj->unk8.cb10 = gAppearCallback10Class;
    if (flags & 1)
        heap_free_b(obj);
}

/* Initialises a T3dC in place: its four vectors get the appear callback and are zeroed, and its matrix becomes identity. Returns t3dc. */
struct T3dC *t3d_c_init(struct T3dC *t3dc)
{
    struct Vec3 *vec = &t3dc->unk8;

    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &t3dc->unk1C;
    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &t3dc->unk30;
    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &t3dc->unk44;
    vec->cb10 = gAppearCallback10Class;
    vec3_zero(vec);
    {
        struct Mat4 *mat = &t3dc->unk58;

        mat->cb40 = gAppearCallback40Class;
        mat4_set_identity(mat);
    }
    return t3dc;
}

/* Walks the subtree that node leads: its next sibling (child4) and its first child (child8), each in turn.
 * node itself must not be null. */
void tree_walk_children(struct T3dNode *node)
{
    if (node->child4 != 0)
        tree_walk_children(node->child4);
    if (node->child8 != 0)
        tree_walk_children(node->child8);
}

/* Sets mat to the identity matrix in 8.8 fixed point (0x100 = 1.0): ones on the diagonal, zeros elsewhere. */
void mat4_set_identity(struct Mat4 *mat)
{
    mat->m[0] = 0x100;
    mat->m[1] = 0;
    mat->m[2] = 0;
    mat->m[3] = 0;
    mat->m[4] = 0;
    mat->m[5] = 0x100;
    mat->m[6] = 0;
    mat->m[7] = 0;
    mat->m[8] = 0;
    mat->m[9] = 0;
    mat->m[10] = 0x100;
    mat->m[11] = 0;
    mat->m[12] = 0;
    mat->m[13] = 0;
    mat->m[14] = 0;
    mat->m[15] = 0x100;
}

void mat4_translate_v(struct Mat4 *m, struct Vec3 *v)
{
    /* Translates matrix m by the vector v. */
    mat4_apply_translate(m, v->x, v->y, v->z);
}

/* Multiplies m by the rotation given as the angles in v (x, y, z; 256 steps a turn), in the
 * Y, X, Z order of mat4_apply_rotate_yxz. */
void mat4_rotate_yxz_v(struct Mat4 *m, struct Vec3 *v)
{
    mat4_apply_rotate_yxz(m, v->x, v->y, v->z);
}

/* Rotates the matrix m by the angles in v (x, y, z); see mat4_apply_rotate_zxy. */
void mat4_rotate_zxy_v(struct Mat4 *m, struct Vec3 *v)
{
    mat4_apply_rotate_zxy(m, v->x, v->y, v->z);
}

/* Scales the matrix m by the factors in v (x, y, z), the vector form of mat4_apply_scale. */
void mat4_scale_v(struct Mat4 *m, struct Vec3 *v)
{
    mat4_apply_scale(m, v->x, v->y, v->z);
}

/* Replaces lhs with lhs * rhs: the product goes through a temporary, then is copied back. */
struct Mat4 *mat4_mul_inplace(struct Mat4 *lhs, struct Mat4 *rhs)
{
    struct Mat4 product;

    mat4_mul(&product, lhs, rhs);
    lhs->m[0] = product.m[0];
    lhs->m[1] = product.m[1];
    lhs->m[2] = product.m[2];
    lhs->m[3] = product.m[3];
    lhs->m[4] = product.m[4];
    lhs->m[5] = product.m[5];
    lhs->m[6] = product.m[6];
    lhs->m[7] = product.m[7];
    lhs->m[8] = product.m[8];
    lhs->m[9] = product.m[9];
    lhs->m[10] = product.m[10];
    lhs->m[11] = product.m[11];
    lhs->m[12] = product.m[12];
    lhs->m[13] = product.m[13];
    lhs->m[14] = product.m[14];
    lhs->m[15] = product.m[15];
    product.cb40 = gAppearCallback40Class;
    return lhs;
}
