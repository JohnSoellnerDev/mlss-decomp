#include "global.h"
#include "ram_routines.h"

#include "t3d.h"
#include "fade.h"

extern u16 gUnk_02000050[];
extern u16 gUnk_02000054;
extern u16 gSys[];
void fade_end(struct Fade *obj);
extern const u8 gAppearCallback10Class[];
extern const u8 gAppearCallback40Class[];
extern const u8 gFadeClass[];
extern const u8 gTaskRemoveClass[];
extern const u8 gHeapTagHdrw[];
extern const u8 gHeapTagHasd[];
extern const u8 gHeapTagT3dc[];
extern const u8 gHeapTagT3dl[];
extern const u8 gHeapTagT3df[];

void heap_free_a(void *p);
void heap_free_b(void *p);
void task_insert(void *node, u8 kind);
void task_remove(void *node, u32 kind);
void mat4_mul(struct Mat4 *out, struct Mat4 *a, struct Mat4 *b);
void mat4_apply_translate(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_rotate_yxz(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_rotate_zxy(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_apply_scale(struct Mat4 *m, s32 x, s32 y, s32 z);
void mat4_set_identity(struct Mat4 *m);
void vec3_zero(struct Vec3 *v);
void vec3_copy(struct Vec3 *dst, struct Vec3 *src);
void tree_walk_children(struct T3dNode *node);
void t3d_node_free(struct T3dNode *node, u32 flags);
struct T3dF *t3d_f_init(struct T3dF *f);
void t3d_node_update(struct T3dNode *node, struct Mat4 *m);
void *heap_alloc2(u32 size, u32 a, const void *table, u32 c);

/* Element-wise sum of two 4x4 matrices: dst = a + b (row-major m[]), and dst gets the
 * matrix's callback class. Returns dst. */
struct Mat4 *mat4_add(struct Mat4 *dst, struct Mat4 *a, struct Mat4 *b)
{
    s32 sum0;
    s32 sum1;
    s32 sum2;
    s32 sum3;
    s32 sum4;
    s32 sum5;
    s32 sum6;
    s32 sum7;
    s32 sum8;
    s32 sum9;
    s32 sum10;
    s32 sum11;
    s32 sum12;
    s32 sum13;
    s32 sum14;
    s32 sum15;

    sum0 = a->m[0] + b->m[0];
    sum1 = a->m[1] + b->m[1];
    sum2 = a->m[2] + b->m[2];
    sum3 = a->m[3] + b->m[3];
    sum4 = a->m[4] + b->m[4];
    sum5 = a->m[5] + b->m[5];
    sum6 = a->m[6] + b->m[6];
    sum7 = a->m[7] + b->m[7];
    sum8 = a->m[8] + b->m[8];
    sum9 = a->m[9] + b->m[9];
    sum10 = a->m[10] + b->m[10];
    sum11 = a->m[11] + b->m[11];
    sum12 = a->m[12] + b->m[12];
    sum13 = a->m[13] + b->m[13];
    sum14 = a->m[14] + b->m[14];
    sum15 = a->m[15] + b->m[15];
    dst->cb40 = gAppearCallback40Class;
    dst->m[0] = sum0;
    dst->m[1] = sum1;
    dst->m[2] = sum2;
    dst->m[3] = sum3;
    dst->m[4] = sum4;
    dst->m[5] = sum5;
    dst->m[6] = sum6;
    dst->m[7] = sum7;
    dst->m[8] = sum8;
    dst->m[9] = sum9;
    dst->m[10] = sum10;
    dst->m[11] = sum11;
    dst->m[12] = sum12;
    dst->m[13] = sum13;
    dst->m[14] = sum14;
    dst->m[15] = sum15;
    return dst;
}

/* Copies all 16 entries of src into dst (row-major m[]). The callback class word is left alone. */
void mat4_copy(struct Mat4 *dst, struct Mat4 *src)
{
    dst->m[0] = src->m[0];
    dst->m[1] = src->m[1];
    dst->m[2] = src->m[2];
    dst->m[3] = src->m[3];
    dst->m[4] = src->m[4];
    dst->m[5] = src->m[5];
    dst->m[6] = src->m[6];
    dst->m[7] = src->m[7];
    dst->m[8] = src->m[8];
    dst->m[9] = src->m[9];
    dst->m[10] = src->m[10];
    dst->m[11] = src->m[11];
    dst->m[12] = src->m[12];
    dst->m[13] = src->m[13];
    dst->m[14] = src->m[14];
    dst->m[15] = src->m[15];
}

/* Destructor for a Mat4: sets its callback class to gAppearCallback40Class, then frees the matrix when
   flags bit 0 is set. */
void obj_callback_40_free(struct Mat4 *obj, u32 flags)
{
    obj->cb40 = gAppearCallback40Class;
    if (flags & 1)
        heap_free_b(obj);
}

/* Fills all 16 words of the matrix from the arguments, in order (e0 first, e15 last), and sets its
   callback class to gAppearCallback40Class. Returns the matrix. */
struct Mat4 *mat4_init_words(struct Mat4 *m, s32 e0, s32 e1, s32 e2, s32 e3, s32 e4, s32 e5, s32 e6, s32 e7, s32 e8, s32 e9, s32 e10, s32 e11, s32 e12, s32 e13, s32 e14, s32 e15)
{
    m->cb40 = gAppearCallback40Class;
    m->m[0] = e0;
    m->m[1] = e1;
    m->m[2] = e2;
    m->m[3] = e3;
    m->m[4] = e4;
    m->m[5] = e5;
    m->m[6] = e6;
    m->m[7] = e7;
    m->m[8] = e8;
    m->m[9] = e9;
    m->m[10] = e10;
    m->m[11] = e11;
    m->m[12] = e12;
    m->m[13] = e13;
    m->m[14] = e14;
    m->m[15] = e15;
    return m;
}
