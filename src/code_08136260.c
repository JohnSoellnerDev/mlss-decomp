/* agbcc: -fno-builtin */
#include "global.h"
#include "ram_routines.h"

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

struct TaskObj
{
    u8 filler0[0x14];
    void *owner14;
    const void *cb18;
};

struct T3dF;

struct T3dVertex;
struct T3dFace;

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

static inline void mat4_copy_words(struct Mat4 *d, struct Mat4 *s)
{
    d->m[0] = s->m[0];
    d->m[1] = s->m[1];
    d->m[2] = s->m[2];
    d->m[3] = s->m[3];
    d->m[4] = s->m[4];
    d->m[5] = s->m[5];
    d->m[6] = s->m[6];
    d->m[7] = s->m[7];
    d->m[8] = s->m[8];
    d->m[9] = s->m[9];
    d->m[10] = s->m[10];
    d->m[11] = s->m[11];
    d->m[12] = s->m[12];
    d->m[13] = s->m[13];
    d->m[14] = s->m[14];
    d->m[15] = s->m[15];
    s->cb40 = gAppearCallback40Class;
}

// m = m * b, through a temporary on the stack.
static inline void mat4_mul_into(struct Mat4 *m, struct Mat4 *b)
{
    struct Mat4 out;
    mat4_mul(&out, m, b);
    mat4_copy_words(m, &out);
}

// d = a * b, through a temporary on the stack.
static inline void mat4_mul_store(struct Mat4 *d, struct Mat4 *a, struct Mat4 *b)
{
    struct Mat4 out;
    mat4_mul(&out, a, b);
    mat4_copy_words(d, &out);
}

// The node's world matrix: its local matrix times the parent's, through a temporary.
static inline void t3d_f_set_world(struct T3dF *f, struct Mat4 *parent)
{
    struct Mat4 out;
    struct Mat4 *tmp = &out;

    mat4_mul(tmp, &f->unk48, parent);
    mat4_copy_words(&f->unk8C, tmp);
}

static inline void t3d_node_set_world(struct T3dNode *node, struct Mat4 *parent)
{
    struct Mat4 out;

    mat4_mul(&out, &node->local, parent);
    mat4_copy_words(&node->world, &out);
}

void *memcpy(void *dst, const void *src, unsigned long n);

static inline void vec3_clear(struct Vec3 *v)
{
    v->x = 0;
    v->y = 0;
    v->z = 0;
}

// Copies a face's vertex index and returns it re-read as int (t3d_load_nodes).
static inline s32 t3d_copy_index2(u16 *dst, const vu16 *src)
{
    *dst = *src;
    return *src;
}

static inline struct Vec3 *vec3_xform_copy(struct Vec3 *dst, struct Vec3 *v, struct Mat4 *m)
{
    struct Vec3 tmp;

    tmp.cb10 = gAppearCallback10Class;
    vec3_zero(&tmp);
    tmp.x = v->x * m->m[0] + v->y * m->m[4] + v->z * m->m[8] + m->m[12];
    tmp.y = v->x * m->m[1] + v->y * m->m[5] + v->z * m->m[9] + m->m[13];
    tmp.z = v->x * m->m[2] + v->y * m->m[6] + v->z * m->m[10] + m->m[14];
    dst->cb10 = gAppearCallback10Class;
    vec3_copy(dst, &tmp);
    tmp.cb10 = gAppearCallback10Class;
    return dst;
}

// Vec3 constructor and destructor parts (C++ in the original).
static inline void vec3_init(struct Vec3 *v)
{
    v->cb10 = gAppearCallback10Class;
    vec3_zero(v);
}

static inline void vec3_set_class(struct Vec3 *v)
{
    v->cb10 = gAppearCallback10Class;
}

static inline void vec3_set_xform(struct Vec3 *dst, struct Vec3 *v, struct Mat4 *m)
{
    dst->x = v->x * m->m[0] + v->y * m->m[4] + v->z * m->m[8] + m->m[12];
    dst->y = v->x * m->m[1] + v->y * m->m[5] + v->z * m->m[9] + m->m[13];
    dst->z = v->x * m->m[2] + v->y * m->m[6] + v->z * m->m[10] + m->m[14];
}

// dst is constructed as v * m.
static inline void vec3_init_xform(struct Vec3 *dst, struct Vec3 *v, struct Mat4 *m)
{
    vec3_init(dst);
    vec3_set_xform(dst, v, m);
}

static inline void vec3_assign(struct Vec3 *dst, struct Vec3 *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

// dst = v * m (x, y and z only).
static inline void vec3_xform_store(struct Vec3 *dst, struct Vec3 *v, struct Mat4 *m)
{
    struct Vec3 ret;
    struct Vec3 tmp;

    tmp.cb10 = gAppearCallback10Class;
    vec3_zero(&tmp);
    tmp.x = v->x * m->m[0] + v->y * m->m[4] + v->z * m->m[8] + m->m[12];
    tmp.y = v->x * m->m[1] + v->y * m->m[5] + v->z * m->m[9] + m->m[13];
    tmp.z = v->x * m->m[2] + v->y * m->m[6] + v->z * m->m[10] + m->m[14];
    ret.cb10 = gAppearCallback10Class;
    vec3_copy(&ret, &tmp);
    tmp.cb10 = gAppearCallback10Class;
    memcpy(&ret, &ret, sizeof(ret));
    dst->x = ret.x;
    dst->y = ret.y;
    dst->z = ret.z;
    ret.cb10 = gAppearCallback10Class;
}

/* Moves matrix m by (x, y, z): builds a translation matrix (1.0 = 0x100, 8.8 fixed point, as
   in the identity diagonal) and multiplies m by it. */
void mat4_apply_translate(struct Mat4 *m, s32 x, s32 y, s32 z)
{
    struct Mat4 translate;
    s32 one = 0x100, zero = 0;
    translate.cb40 = gAppearCallback40Class;
    translate.m[0] = one;
    translate.m[1] = zero;
    translate.m[2] = zero;
    translate.m[3] = zero;
    translate.m[4] = zero;
    translate.m[5] = one;
    translate.m[6] = zero;
    translate.m[7] = zero;
    translate.m[8] = zero;
    translate.m[9] = zero;
    translate.m[10] = one;
    translate.m[11] = zero;
    translate.m[12] = x;
    translate.m[13] = y;
    translate.m[14] = z;
    translate.m[15] = one;
    mat4_mul_into(m, &translate);
    translate.cb40 = gAppearCallback40Class;
}

/* Resets a T3dF transform block: sets the three vectors (root, unk20, unk34) to
 * zero with the vector class callback, sets the two matrices (unk48, unk8C) to
 * identity with the matrix class callback, and clears the counters and the
 * remaining fields. Returns f. */
struct T3dF *t3d_f_init(struct T3dF *f)
{
    struct Vec3 *v = (struct Vec3 *)&f->root;
    struct Vec3 *v2;
    struct Vec3 *v3;
    struct Mat4 *m;

    v->cb10 = gAppearCallback10Class;
    vec3_zero(v);
    v2 = &f->unk20;
    v2->cb10 = gAppearCallback10Class;
    vec3_zero(v2);
    v3 = &f->unk34;
    v3->cb10 = gAppearCallback10Class;
    vec3_zero(v3);
    m = &f->unk48;
    m->cb40 = gAppearCallback40Class;
    mat4_set_identity(m);
    m = &f->unk8C;
    m->cb40 = gAppearCallback40Class;
    mat4_set_identity(m);
    f->unk0 = 0;
    f->unk4 = 0;
    f->count8 = 0;
    f->root = 0;
    v->y = 0;
    v->z = 0;
    v2->x = 0;
    v2->y = 0;
    v2->z = 0;
    v3->x = 0;
    v3->y = 0;
    v3->z = 0;
    f->unkD4 = 0;
    f->unkDC = 0;
    f->unkD0 = 0;
    f->unkD8 = 0;
    return f;
}

/* Frees a 3D node: its two child nodes go first (flags 3), then its vertex and face blocks (each
 * counted by the word before it) and the appear callbacks that point into them are reset, and the
 * node itself is freed when flags bit 0 is set. */
void t3d_node_free(struct T3dNode *node, u32 flags)
{
    struct T3dF *t3d = (struct T3dF *)node;
    const void **facesSlot;
    const void **verticesSlot;
    struct Mat4 *mat48;
    struct Mat4 *mat8C;
    struct Vec3 *vec20;
    struct Vec3 *vec34;
    struct Vec3 *vecRoot;
    u8 *block;
    u8 *end;

    if (node->child4 != NULL) {
        t3d_node_free(node->child4, 3);
        node->child4 = NULL;
    }
    if (node->child8 != NULL) {
        t3d_node_free(node->child8, 3);
        node->child8 = NULL;
    }
    block = (u8 *)t3d->unkD4;
    verticesSlot = (const void **)&t3d->unkD4;
    facesSlot = (const void **)&t3d->unkDC;
    mat8C = &t3d->unk8C;
    mat48 = &t3d->unk48;
    vec34 = &t3d->unk34;
    vec20 = &t3d->unk20;
    vecRoot = (struct Vec3 *)&t3d->root;
    if (block != NULL) {
        end = block + ((u32 *)block)[-1] * 0x34;
        while ((u8 *)t3d->unkD4 != end) {
            end -= 0x34;
            ((struct Vec3 *)(end + 0x14))->cb10 = gAppearCallback10Class;
            ((struct Vec3 *)end)->cb10 = gAppearCallback10Class;
        }
        heap_free_a((u8 *)*verticesSlot - 4);
        *verticesSlot = NULL;
    }
    block = (u8 *)*facesSlot;
    if (block != NULL) {
        end = block + ((u32 *)block)[-1] * 0x24;
        while ((u8 *)*(void **)facesSlot != end) {
            end -= 0x24;
            ((struct Vec3 *)(end + 0x10))->cb10 = gAppearCallback10Class;
        }
        heap_free_a((u8 *)*facesSlot - 4);
        *facesSlot = NULL;
    }
    mat8C->cb40 = gAppearCallback40Class;
    mat48->cb40 = gAppearCallback40Class;
    vec34->cb10 = gAppearCallback10Class;
    vec20->cb10 = gAppearCallback10Class;
    vecRoot->cb10 = gAppearCallback10Class;
    if (flags & 1)
        heap_free_b(node);
}
void *heap_alloc_raw(u32 pool, u32 size, const u8 *tag);
extern const u8 gHeapTagT3dv[];
extern const u8 gHeapTagT3dp[];
void t3d_load_nodes(struct T3dF *f, s32 nVerts, u32 *verts, s32 nFaces, u16 *const volatile *faces)
{
    s32 i;
    struct T3dVertex *v;
    s32 a;
    s32 b;
    s32 c;
    s32 e1x;
    s32 e1y;
    s32 e1z;
    s32 e2x;
    s32 e2y;
    s32 e2z;
    s32 nx;
    s32 ny;
    s32 nz;
    s32 len;
    s32 count;

    f->unkD0 = nVerts;
    f->unkD4 = heap_alloc_raw(1, nVerts * sizeof(struct T3dVertex), gHeapTagT3dv);
    for (i = 0; i < f->unkD0; i++)
    {
        f->unkD4[i].pos.x = ((s32 *)verts[i])[0];
        f->unkD4[i].pos.y = ((s32 *)verts[i])[1];
        f->unkD4[i].pos.z = ((s32 *)verts[i])[2];
        vec3_clear(&f->unkD4[i].unk14);
        f->unkD4[i].faceCount = 0;
    }
    f->unkD8 = nFaces;
    f->unkDC = heap_alloc_raw(1, nFaces * sizeof(struct T3dFace), gHeapTagT3dp);
    for (i = 0; i < f->unkD8; i++)
    {
        f->unkDC[i].unkA = faces[i][3];
        a = t3d_copy_index2(&f->unkDC[i].idx[0], &faces[i][0]) & 0xFFFF;
        b = t3d_copy_index2(&f->unkDC[i].idx[1], &faces[i][1]) & 0xFFFF;
        c = t3d_copy_index2(&f->unkDC[i].idx[2], &faces[i][2]) & 0xFFFF;
        v = f->unkD4;
        e1x = v[b].pos.x - v[a].pos.x;
        e1y = v[b].pos.y - v[a].pos.y;
        e1z = v[b].pos.z - v[a].pos.z;
        e2x = v[c].pos.x - v[b].pos.x;
        e2y = v[c].pos.y - v[b].pos.y;
        e2z = v[c].pos.z - v[b].pos.z;
        nx = e1y * e2z - e1z * e2y;
        ny = e1z * e2x - e1x * e2z;
        nz = e1x * e2y - e1y * e2x;
        len = MATH_ROUTINE(s32 (*)(s32), iwram_sqrt)(nx * nx + ny * ny + nz * nz);
        nx /= len;
        ny /= len;
        nz /= len;
        f->unkDC[i].unk10.x = nx;
        f->unkDC[i].unk10.y = ny;
        f->unkDC[i].unk10.z = nz;
        f->unkD4[a].unk14.x += nx;
        f->unkD4[a].unk14.y += ny;
        f->unkD4[a].unk14.z += nz;
        f->unkD4[a].faceCount++;
        f->unkD4[b].unk14.x += nx;
        f->unkD4[b].unk14.y += ny;
        f->unkD4[b].unk14.z += nz;
        f->unkD4[b].faceCount++;
        f->unkD4[c].unk14.x += nx;
        f->unkD4[c].unk14.y += ny;
        f->unkD4[c].unk14.z += nz;
        f->unkD4[c].faceCount++;
    }
    for (i = 0; i < f->unkD0; i++)
    {
        count = f->unkD4[i].faceCount;
        if (count != 0)
        {
            f->unkD4[i].unk14.x /= count;
            f->unkD4[i].unk14.y /= count;
            f->unkD4[i].unk14.z /= count;
        }
    }
}

void *memcpy(void *dst, const void *src, unsigned long n);
void t3d_node_update(struct T3dNode *node, struct Mat4 *m)
{
    struct Vec3 p;
    union {
        struct Mat4 world;
        struct {
            struct Vec3 ret;
            struct Vec3 tmp;
        } v;
    } t;
    struct Mat4 *local;
    struct Vec3 *v;
    s32 i;
    struct T3dNode *child;
    s32 *count;
    s32 n;

    p.cb10 = gAppearCallback10Class;
    vec3_zero(&p);
    local = &node->local;
    local->m[0] = 0x100;
    local->m[1] = 0;
    local->m[2] = 0;
    local->m[3] = 0;
    local->m[4] = 0;
    local->m[5] = 0x100;
    local->m[6] = 0;
    local->m[7] = 0;
    local->m[8] = 0;
    local->m[9] = 0;
    local->m[10] = 0x100;
    local->m[11] = 0;
    local->m[12] = 0;
    local->m[13] = 0;
    local->m[14] = 0;
    local->m[15] = 0x100;
    v = &node->scale;
    mat4_apply_scale(local, v->x, v->y, v->z);
    v = &node->rot;
    mat4_apply_rotate_zxy(local, v->x, v->y, v->z);
    v = &node->pos;
    mat4_apply_translate(local, v->x, v->y, v->z);
    mat4_mul(&t.world, local, m);
    mat4_copy_words(&node->world, &t.world);
    for (i = 0; i < node->vertexCount; i++) {
        s32 scale;

        vec3_init_xform(&t.v.tmp, &node->vertices[i].pos, &node->world);
        vec3_set_class(&t.v.ret);
        vec3_copy(&t.v.ret, &t.v.tmp);
        vec3_set_class(&t.v.tmp);
        memcpy(&t.v.ret, &t.v.ret, sizeof(t.v.ret));
        vec3_assign(&p, &t.v.ret);
        vec3_set_class(&t.v.ret);
        scale = MATH_ROUTINE(s32 (*)(s32, s32), iwram_div)(400, p.z);
        node->vertices[i].screenX = p.x * scale + 120;
        node->vertices[i].screenY = 80 - p.y * scale;
    }
    i = 0;
    n = node->faceCount;
    count = &node->faceCount;
    child = node->child4;
    if (i < n) {
        do {
            u16 a = node->faces[i].idx[0];
            u16 b = node->faces[i].idx[1];
            u16 c = node->faces[i].idx[2];

            node->faces[i].flags = 0;
            if (node->vertices[a].pos.z < 0 || node->vertices[b].pos.z < 0 || node->vertices[c].pos.z < 0)
                node->faces[i].flags |= 0x10;
            else if ((node->vertices[a].screenX - node->vertices[b].screenX) * (node->vertices[c].screenY - node->vertices[a].screenY)
                     - (node->vertices[a].screenY - node->vertices[b].screenY) * (node->vertices[c].screenX - node->vertices[a].screenX) > 0)
                node->faces[i].flags |= 0x10;
            else
                node->faces[i].depth = (node->vertices[a].pos.z + node->vertices[b].pos.z + node->vertices[c].pos.z) << 8;
        } while (++i < *count);
    }
    if (child != NULL)
        t3d_node_update(child, &node->world);
    if (node->child8 != NULL)
        t3d_node_update(node->child8, &node->world);
    p.cb10 = gAppearCallback10Class;
}
