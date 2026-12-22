/* agbcc: -fno-builtin */
/* Matrix and vector math, plus the 3D transform nodes and model. */

#include <string.h>
#include "global.h"
#include "system/ram_routines.h"
#include "math/matrix.h"
#include "system/agb_main.h"

extern const u8 gAppearCallback40Class[];

// Constructs r from its 16 entries, row by row (the callback word first).
static inline void mat4_build(struct Mat4 *r, s32 m0, s32 m1, s32 m2, s32 m3, s32 m4, s32 m5, s32 m6, s32 m7,
                              s32 m8, s32 m9, s32 m10, s32 m11, s32 m12, s32 m13, s32 m14, s32 m15)
{
    r->vtable = gAppearCallback40Class;
    r->m[0] = m0;
    r->m[1] = m1;
    r->m[2] = m2;
    r->m[3] = m3;
    r->m[4] = m4;
    r->m[5] = m5;
    r->m[6] = m6;
    r->m[7] = m7;
    r->m[8] = m8;
    r->m[9] = m9;
    r->m[10] = m10;
    r->m[11] = m11;
    r->m[12] = m12;
    r->m[13] = m13;
    r->m[14] = m14;
    r->m[15] = m15;
}

/* Multiplies two 4x4 matrices (row-major m[]): out = lhs * rhs, stored through mat4_build. */
struct Mat4 *mat4_mul(struct Mat4 *out, struct Mat4 *lhs, struct Mat4 *rhs)
{
    mat4_build(
        out, lhs->m[0] * rhs->m[0] + lhs->m[1] * rhs->m[4] + lhs->m[2] * rhs->m[8] + lhs->m[3] * rhs->m[12],
        lhs->m[0] * rhs->m[1] + lhs->m[1] * rhs->m[5] + lhs->m[2] * rhs->m[9] + lhs->m[3] * rhs->m[13],
        lhs->m[0] * rhs->m[2] + lhs->m[1] * rhs->m[6] + lhs->m[2] * rhs->m[10] + lhs->m[3] * rhs->m[14],
        lhs->m[0] * rhs->m[3] + lhs->m[1] * rhs->m[7] + lhs->m[2] * rhs->m[11] + lhs->m[3] * rhs->m[15],
        lhs->m[4] * rhs->m[0] + lhs->m[5] * rhs->m[4] + lhs->m[6] * rhs->m[8] + lhs->m[7] * rhs->m[12],
        lhs->m[4] * rhs->m[1] + lhs->m[5] * rhs->m[5] + lhs->m[6] * rhs->m[9] + lhs->m[7] * rhs->m[13],
        lhs->m[4] * rhs->m[2] + lhs->m[5] * rhs->m[6] + lhs->m[6] * rhs->m[10] + lhs->m[7] * rhs->m[14],
        lhs->m[4] * rhs->m[3] + lhs->m[5] * rhs->m[7] + lhs->m[6] * rhs->m[11] + lhs->m[7] * rhs->m[15],
        lhs->m[8] * rhs->m[0] + lhs->m[9] * rhs->m[4] + lhs->m[10] * rhs->m[8] + lhs->m[11] * rhs->m[12],
        lhs->m[8] * rhs->m[1] + lhs->m[9] * rhs->m[5] + lhs->m[10] * rhs->m[9] + lhs->m[11] * rhs->m[13],
        lhs->m[8] * rhs->m[2] + lhs->m[9] * rhs->m[6] + lhs->m[10] * rhs->m[10] + lhs->m[11] * rhs->m[14],
        lhs->m[8] * rhs->m[3] + lhs->m[9] * rhs->m[7] + lhs->m[10] * rhs->m[11] + lhs->m[11] * rhs->m[15],
        lhs->m[12] * rhs->m[0] + lhs->m[13] * rhs->m[4] + lhs->m[14] * rhs->m[8] + lhs->m[15] * rhs->m[12],
        lhs->m[12] * rhs->m[1] + lhs->m[13] * rhs->m[5] + lhs->m[14] * rhs->m[9] + lhs->m[15] * rhs->m[13],
        lhs->m[12] * rhs->m[2] + lhs->m[13] * rhs->m[6] + lhs->m[14] * rhs->m[10] + lhs->m[15] * rhs->m[14],
        lhs->m[12] * rhs->m[3] + lhs->m[13] * rhs->m[7] + lhs->m[14] * rhs->m[11] + lhs->m[15] * rhs->m[15]);
    return out;
}

// Copies the 16 entries of the temporary p into m, then resets p's callback word.
static inline void mat4_copy_temp(struct Mat4 *m, struct Mat4 *p)
{
    m->m[0] = p->m[0];
    m->m[1] = p->m[1];
    m->m[2] = p->m[2];
    m->m[3] = p->m[3];
    m->m[4] = p->m[4];
    m->m[5] = p->m[5];
    m->m[6] = p->m[6];
    m->m[7] = p->m[7];
    m->m[8] = p->m[8];
    m->m[9] = p->m[9];
    m->m[10] = p->m[10];
    m->m[11] = p->m[11];
    m->m[12] = p->m[12];
    m->m[13] = p->m[13];
    m->m[14] = p->m[14];
    m->m[15] = p->m[15];
    p->vtable = gAppearCallback40Class;
}

// m = m * sc, through a temporary on the stack.
static inline void mat4_mul_into(struct Mat4 *m, struct Mat4 *sc)
{
    struct Mat4 out;
    mat4_mul(&out, m, sc);
    mat4_copy_temp(m, &out);
}

// The rotation builders construct their matrices with mat4_build (defined above mat4_mul).
#define mat4_set mat4_build

/* Scales m by x, y, z: multiplies it by a diagonal scale matrix (0x100 = 1.0 in fixed point). */
void mat4_apply_scale(struct Mat4 *m, s32 x, s32 y, s32 z)
{
    struct Mat4 scale;
    s32 zero = 0, one = 0x100;
    scale.vtable = gAppearCallback40Class;
    scale.m[0] = x;
    scale.m[1] = zero;
    scale.m[2] = zero;
    scale.m[3] = zero;
    scale.m[4] = zero;
    scale.m[5] = y;
    scale.m[6] = zero;
    scale.m[7] = zero;
    scale.m[8] = zero;
    scale.m[9] = zero;
    scale.m[10] = z;
    scale.m[11] = zero;
    scale.m[12] = zero;
    scale.m[13] = zero;
    scale.m[14] = zero;
    scale.m[15] = one;
    mat4_mul_into(m, &scale);
    scale.vtable = gAppearCallback40Class;
}

/* Multiplies m by a rotation: z first, then x, then y (the ZXY order). Angles are 0-255 for a full turn. */
void mat4_apply_rotate_zxy(struct Mat4 *m, s32 angleX, s32 angleY, s32 angleZ)
{
    struct Mat4 rotX;
    struct Mat4 rotY;
    struct Mat4 rotZ;
    struct Mat4 rotZXY;
    struct Mat4 rotZX;
    s32 sinX = gSineTable[angleX & 0xFF] / 0x40;
    s32 cosX = gCosineTable[angleX & 0xFF] / 0x40;
    s32 sinY = gSineTable[angleY & 0xFF] / 0x40;
    s32 cosY = gCosineTable[angleY & 0xFF] / 0x40;
    s32 sinZ = gSineTable[angleZ & 0xFF] / 0x40;
    s32 cosZ = gCosineTable[angleZ & 0xFF] / 0x40;

    mat4_build(&rotX, 0x100, 0, 0, 0, 0, cosX, sinX, 0, 0, -sinX, cosX, 0, 0, 0, 0, 0x100);
    mat4_build(&rotY, cosY, 0, -sinY, 0, 0, 0x100, 0, 0, sinY, 0, cosY, 0, 0, 0, 0, 0x100);
    mat4_build(&rotZ, cosZ, sinZ, 0, 0, -sinZ, cosZ, 0, 0, 0, 0, 0x100, 0, 0, 0, 0, 0x100);
    mat4_mul(&rotZX, &rotZ, &rotX);
    mat4_mul(&rotZXY, &rotZX, &rotY);
    mat4_mul_into(m, &rotZXY);
    rotZXY.vtable = gAppearCallback40Class;
    rotZX.vtable = gAppearCallback40Class;
    rotZ.vtable = gAppearCallback40Class;
    rotY.vtable = gAppearCallback40Class;
    rotX.vtable = gAppearCallback40Class;
}

/* Multiplies m by a rotation of angles x, y, z (256 units to a turn, about the X, Y and Z axes),
 * composed as Ry * Rx * Rz. */
void mat4_apply_rotate_yxz(struct Mat4 *m, s32 x, s32 y, s32 z)
{
    struct Mat4 rx;
    struct Mat4 ry;
    struct Mat4 rz;
    struct Mat4 ryxz;
    struct Mat4 ryx;
    s32 sinX = gSineTable[x & 0xFF] / 0x40;
    s32 cosX = gCosineTable[x & 0xFF] / 0x40;
    s32 sinY = gSineTable[y & 0xFF] / 0x40;
    s32 cosY = gCosineTable[y & 0xFF] / 0x40;
    s32 sinZ = gSineTable[z & 0xFF] / 0x40;
    s32 cosZ = gCosineTable[z & 0xFF] / 0x40;

    mat4_set(&rx, 0x100, 0, 0, 0, 0, cosX, sinX, 0, 0, -sinX, cosX, 0, 0, 0, 0, 0x100);
    mat4_set(&ry, cosY, 0, -sinY, 0, 0, 0x100, 0, 0, sinY, 0, cosY, 0, 0, 0, 0, 0x100);
    mat4_set(&rz, cosZ, sinZ, 0, 0, -sinZ, cosZ, 0, 0, 0, 0, 0x100, 0, 0, 0, 0, 0x100);
    mat4_mul(&ryx, &ry, &rx);
    mat4_mul(&ryxz, &ryx, &rz);
    mat4_mul_into(m, &ryxz);
    ryxz.vtable = gAppearCallback40Class;
    ryx.vtable = gAppearCallback40Class;
    rz.vtable = gAppearCallback40Class;
    ry.vtable = gAppearCallback40Class;
    rx.vtable = gAppearCallback40Class;
}

extern const u8 gAppearCallback10Class[];

static inline void vec3_clear(struct Vec3Obj *v)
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

// Vec3 constructor and destructor parts (C++ in the original).
static inline void vec3_construct(struct Vec3Obj *v)
{
    v->vtable = gAppearCallback10Class;
    vec3_zero(v);
}

static inline void vec3_set_class(struct Vec3Obj *v)
{
    v->vtable = gAppearCallback10Class;
}

static inline void vec3_set_xform(struct Vec3Obj *dst, struct Vec3Obj *v, struct Mat4 *m)
{
    dst->x = v->x * m->m[0] + v->y * m->m[4] + v->z * m->m[8] + m->m[12];
    dst->y = v->x * m->m[1] + v->y * m->m[5] + v->z * m->m[9] + m->m[13];
    dst->z = v->x * m->m[2] + v->y * m->m[6] + v->z * m->m[10] + m->m[14];
}

// dst is constructed as v * m.
static inline void vec3_init_xform(struct Vec3Obj *dst, struct Vec3Obj *v, struct Mat4 *m)
{
    vec3_construct(dst);
    vec3_set_xform(dst, v, m);
}

static inline void vec3_assign(struct Vec3Obj *dst, struct Vec3Obj *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

/* Moves matrix m by (x, y, z): builds a translation matrix (1.0 = 0x100, 8.8 fixed point, as
   in the identity diagonal) and multiplies m by it. */
void mat4_apply_translate(struct Mat4 *m, s32 x, s32 y, s32 z)
{
    struct Mat4 translate;
    s32 one = 0x100, zero = 0;
    translate.vtable = gAppearCallback40Class;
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
    translate.vtable = gAppearCallback40Class;
}

/* Constructor of a node: no relatives, no vertices, and all its vectors zero. Returns node. */
struct T3dNode *t3d_f_init(struct T3dNode *node)
{
    struct Vec3Obj *scale = &node->scale;
    struct Vec3Obj *rot;
    struct Vec3Obj *pos;
    struct Mat4 *m;

    scale->vtable = gAppearCallback10Class;
    vec3_zero(scale);
    rot = &node->rot;
    rot->vtable = gAppearCallback10Class;
    vec3_zero(rot);
    pos = &node->pos;
    pos->vtable = gAppearCallback10Class;
    vec3_zero(pos);
    m = &node->local;
    m->vtable = gAppearCallback40Class;
    mat4_set_identity(m);
    m = &node->world;
    m->vtable = gAppearCallback40Class;
    mat4_set_identity(m);
    node->parent = NULL;
    node->next = NULL;
    node->child = NULL;
    scale->x = 0;
    scale->y = 0;
    scale->z = 0;
    rot->x = 0;
    rot->y = 0;
    rot->z = 0;
    pos->x = 0;
    pos->y = 0;
    pos->z = 0;
    node->vertices = NULL;
    node->faces = NULL;
    node->vertexCount = 0;
    node->faceCount = 0;
    return node;
}

/* Destructor of a node: frees its next sibling and its first child, then its vertices and faces, and with bit
 * 0 of flags the node itself. */
void t3d_node_free(struct T3dNode *node, u32 flags)
{
    const void **facesSlot;
    const void **verticesSlot;
    struct Mat4 *local;
    struct Mat4 *world;
    struct Vec3Obj *rot;
    struct Vec3Obj *pos;
    struct Vec3Obj *scale;
    u8 *block;
    u8 *end;

    if (node->next != NULL)
    {
        t3d_node_free(node->next, 3);
        node->next = NULL;
    }
    if (node->child != NULL)
    {
        t3d_node_free(node->child, 3);
        node->child = NULL;
    }
    block = (u8 *)node->vertices;
    verticesSlot = (const void **)&node->vertices;
    facesSlot = (const void **)&node->faces;
    world = &node->world;
    local = &node->local;
    pos = &node->pos;
    rot = &node->rot;
    scale = &node->scale;
    if (block != NULL)
    {
        end = block + ((u32 *)block)[-1] * sizeof(struct T3dVertex);
        while ((u8 *)node->vertices != end)
        {
            end -= sizeof(struct T3dVertex);
            ((struct Vec3Obj *)(end + 0x14))->vtable = gAppearCallback10Class;
            ((struct Vec3Obj *)end)->vtable = gAppearCallback10Class;
        }
        heap_free_a((u8 *)*verticesSlot - 4);
        *verticesSlot = NULL;
    }
    block = (u8 *)*facesSlot;
    if (block != NULL)
    {
        end = block + ((u32 *)block)[-1] * sizeof(struct T3dFace);
        while (*(void **)facesSlot != end)
        {
            end -= sizeof(struct T3dFace);
            ((struct Vec3Obj *)(end + 0x10))->vtable = gAppearCallback10Class;
        }
        heap_free_a((u8 *)*facesSlot - 4);
        *facesSlot = NULL;
    }
    world->vtable = gAppearCallback40Class;
    local->vtable = gAppearCallback40Class;
    pos->vtable = gAppearCallback10Class;
    rot->vtable = gAppearCallback10Class;
    scale->vtable = gAppearCallback10Class;
    if (flags & 1)
        heap_free_b(node);
}

extern const u8 gHeapTagT3dv[];
extern const u8 gHeapTagT3dp[];

void t3d_load_nodes(struct T3dNode *node, s32 nVerts, u32 *verts, s32 nFaces, u16 *const volatile *faces)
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

    node->vertexCount = nVerts;
    node->vertices = heap_alloc_raw(1, nVerts * sizeof(struct T3dVertex), gHeapTagT3dv);
    for (i = 0; i < node->vertexCount; i++)
    {
        node->vertices[i].pos.x = ((s32 *)verts[i])[0];
        node->vertices[i].pos.y = ((s32 *)verts[i])[1];
        node->vertices[i].pos.z = ((s32 *)verts[i])[2];
        vec3_clear(&node->vertices[i].normal);
        node->vertices[i].faceCount = 0;
    }
    node->faceCount = nFaces;
    node->faces = heap_alloc_raw(1, nFaces * sizeof(struct T3dFace), gHeapTagT3dp);
    for (i = 0; i < node->faceCount; i++)
    {
        node->faces[i].unkA = faces[i][3];
        a = t3d_copy_index2(&node->faces[i].idx[0], &faces[i][0]) & 0xFFFF;
        b = t3d_copy_index2(&node->faces[i].idx[1], &faces[i][1]) & 0xFFFF;
        c = t3d_copy_index2(&node->faces[i].idx[2], &faces[i][2]) & 0xFFFF;
        v = node->vertices;
        e1x = v[b].pos.x - v[a].pos.x;
        e1y = v[b].pos.y - v[a].pos.y;
        e1z = v[b].pos.z - v[a].pos.z;
        e2x = v[c].pos.x - v[b].pos.x;
        e2y = v[c].pos.y - v[b].pos.y;
        e2z = v[c].pos.z - v[b].pos.z;
        nx = e1y * e2z - e1z * e2y;
        ny = e1z * e2x - e1x * e2z;
        nz = e1x * e2y - e1y * e2x;
        len = SQRT(nx * nx + ny * ny + nz * nz);
        nx /= len;
        ny /= len;
        nz /= len;
        node->faces[i].normal.x = nx;
        node->faces[i].normal.y = ny;
        node->faces[i].normal.z = nz;
        node->vertices[a].normal.x += nx;
        node->vertices[a].normal.y += ny;
        node->vertices[a].normal.z += nz;
        node->vertices[a].faceCount++;
        node->vertices[b].normal.x += nx;
        node->vertices[b].normal.y += ny;
        node->vertices[b].normal.z += nz;
        node->vertices[b].faceCount++;
        node->vertices[c].normal.x += nx;
        node->vertices[c].normal.y += ny;
        node->vertices[c].normal.z += nz;
        node->vertices[c].faceCount++;
    }
    for (i = 0; i < node->vertexCount; i++)
    {
        count = node->vertices[i].faceCount;
        if (count != 0)
        {
            node->vertices[i].normal.x /= count;
            node->vertices[i].normal.y /= count;
            node->vertices[i].normal.z /= count;
        }
    }
}

void t3d_node_update(struct T3dNode *node, struct Mat4 *m)
{
    struct Vec3Obj p;

    union
    {
        struct Mat4 world;

        struct
        {
            struct Vec3Obj ret;
            struct Vec3Obj tmp;
        } v;
    } t;
    struct Mat4 *local;
    struct Vec3Obj *v;
    s32 i;
    struct T3dNode *child;
    s32 *count;
    s32 n;

    p.vtable = gAppearCallback10Class;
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
    mat4_copy_temp(&node->world, &t.world);
    for (i = 0; i < node->vertexCount; i++)
    {
        s32 scale;

        vec3_init_xform(&t.v.tmp, &node->vertices[i].pos, &node->world);
        vec3_set_class(&t.v.ret);
        vec3_copy(&t.v.ret, &t.v.tmp);
        vec3_set_class(&t.v.tmp);
        memcpy(&t.v.ret, &t.v.ret, sizeof t.v.ret);
        vec3_assign(&p, &t.v.ret);
        vec3_set_class(&t.v.ret);
        scale = DIV(400, p.z);
        node->vertices[i].screenX = p.x * scale + 120;
        node->vertices[i].screenY = 80 - p.y * scale;
    }
    i = 0;
    n = node->faceCount;
    count = &node->faceCount;
    child = node->next;
    if (i < n)
    {
        do
        {
            u16 a = node->faces[i].idx[0];
            u16 b = node->faces[i].idx[1];
            u16 c = node->faces[i].idx[2];

            node->faces[i].flags = 0;
            if (node->vertices[a].pos.z < 0 || node->vertices[b].pos.z < 0 || node->vertices[c].pos.z < 0)
                node->faces[i].flags |= T3D_FACE_HIDDEN;
            else if ((node->vertices[a].screenX - node->vertices[b].screenX) *
                             (node->vertices[c].screenY - node->vertices[a].screenY) -
                         (node->vertices[a].screenY - node->vertices[b].screenY) *
                             (node->vertices[c].screenX - node->vertices[a].screenX) >
                     0)
                node->faces[i].flags |= T3D_FACE_HIDDEN;
            else
                node->faces[i].depth =
                    (node->vertices[a].pos.z + node->vertices[b].pos.z + node->vertices[c].pos.z) << 8;
        } while (++i < *count);
    }
    if (child != NULL)
        t3d_node_update(child, &node->world);
    if (node->child != NULL)
        t3d_node_update(node->child, &node->world);
    p.vtable = gAppearCallback10Class;
}

extern const u8 gHeapTagT3dc[];
extern const u8 gHeapTagT3dl[];
extern const u8 gHeapTagT3df[];

/* Constructor of a model: a camera, a light and a root node without vertices, all matrices identity. */
struct T3dModel *t3d_model_new(struct T3dModel *model)
{
    struct Mat4 *modelMat = &model->matrix;
    struct T3dCamera *camera;
    struct T3dLight *light;
    struct Vec3Obj *vec;
    struct Mat4 *matrix;
    struct Mat4 *lightMatrix;

    modelMat->vtable = gAppearCallback40Class;
    mat4_set_identity(modelMat);

    camera = heap_alloc2(sizeof(struct T3dCamera), 1, gHeapTagT3dc, 0);
    vec = &camera->vecs[0];
    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &camera->vecs[1];
    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &camera->vecs[2];
    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &camera->vecs[3];
    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    matrix = &camera->matrix;
    matrix->vtable = gAppearCallback40Class;
    mat4_set_identity(matrix);
    model->camera = camera;

    light = heap_alloc2(sizeof(struct T3dLight), 1, gHeapTagT3dl, 0);
    vec = &light->vecs[0];
    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &light->vecs[1];
    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &light->vecs[2];
    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    lightMatrix = &light->matrix;
    lightMatrix->vtable = gAppearCallback40Class;
    mat4_set_identity(lightMatrix);
    model->light = light;

    model->nodeCount = 0;
    model->root = t3d_f_init(heap_alloc2(sizeof(struct T3dNode), 1, gHeapTagT3df, 0));
    return model;
}

/* Destructor of a model: frees its camera, light and nodes, and with bit 0 of flags the model itself. */
void t3d_model_free(struct T3dModel *model, u32 flags)
{
    struct T3dCamera *camera = model->camera;
    struct T3dLight *light;

    if (camera != NULL)
    {
        struct Mat4 *matrix = &camera->matrix;

        matrix->vtable = gAppearCallback40Class;
        camera->vecs[3].vtable = gAppearCallback10Class;
        camera->vecs[2].vtable = gAppearCallback10Class;
        camera->vecs[1].vtable = gAppearCallback10Class;
        camera->vecs[0].vtable = gAppearCallback10Class;
        heap_free_b(camera);
        model->camera = NULL;
    }
    light = model->light;
    if (light != NULL)
    {
        struct Mat4 *lightMatrix = &light->matrix;

        lightMatrix->vtable = gAppearCallback40Class;
        light->vecs[2].vtable = gAppearCallback10Class;
        light->vecs[1].vtable = gAppearCallback10Class;
        light->vecs[0].vtable = gAppearCallback10Class;
        heap_free_b(light);
        model->light = NULL;
    }
    if (model->root != NULL)
    {
        t3d_node_free(model->root, 3);
        model->nodeCount = 0;
        model->root = NULL;
    }
    model->matrix.vtable = gAppearCallback40Class;
    if (flags & 1)
        heap_free_b(model);
}

/* Updates the model's nodes: their matrices start from the camera's, or from the identity without a camera. */
void t3d_model_update(struct T3dModel *model)
{
    struct Mat4 base;
    struct Mat4 *src;

    base.vtable = gAppearCallback40Class;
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
    if (model->camera != NULL)
    {
        src = &model->camera->matrix;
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
    if (model->root != NULL)
        t3d_node_update(model->root, &base);
    base.vtable = gAppearCallback40Class;
}

/* Walks the nodes below the model's root, which does nothing. */
void t3d_f_walk(struct T3dModel *model)
{
    struct T3dNode *node = model->root;

    if (node != NULL)
    {
        if (node->next != NULL)
            tree_walk_children(node->next);
        if (node->child != NULL)
            tree_walk_children(node->child);
    }
}

/* Adds node as the last child of the tree's root (or as the root when the tree is empty) and counts it. */
void t3d_f_append_node(struct T3dModel *model, struct T3dNode *node)
{
    struct T3dNode *root = model->root;

    if (root == NULL)
    {
        model->root = node;
        node->parent = root;
    }
    else
    {
        struct T3dNode *cur = root->child;

        if (cur == NULL)
        {
            root->child = node;
            model->root->child->parent = model->root;
        }
        else
        {
            if (cur->next != NULL)
            {
                do
                    cur = cur->next;
                while (cur->next != NULL);
            }
            cur->next = node;
            node->parent = cur->parent;
        }
    }
    model->nodeCount++;
}

/* Empty callback: does nothing. */
void appear_callback_noop(void)
{
}

/* Destructor of a light. Bit 0 of flags frees it. */
void t3d_l_release(struct T3dLight *obj, u32 flags)
{
    struct Mat4 *matrix = &obj->matrix;

    matrix->vtable = gAppearCallback40Class;
    obj->vecs[2].vtable = gAppearCallback10Class;
    obj->vecs[1].vtable = gAppearCallback10Class;
    obj->vecs[0].vtable = gAppearCallback10Class;
    if (flags & 1)
        heap_free_b(obj);
}

/* Constructor of a light: its vectors zero, its matrix identity. */
struct T3dLight *t3d_l_init(struct T3dLight *obj)
{
    struct Vec3Obj *vec = &obj->vecs[0];

    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &obj->vecs[1];
    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &obj->vecs[2];
    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    {
        struct Mat4 *mat = &obj->matrix;

        mat->vtable = gAppearCallback40Class;
        mat4_set_identity(mat);
    }
    return obj;
}

/* A camera has nothing to free. */
void t3d_c_free(void)
{
}

/* Destructor of a camera. Bit 0 of flags frees it. */
void t3d_c_release(struct T3dCamera *obj, u32 flags)
{
    struct Mat4 *matrix = &obj->matrix;

    matrix->vtable = gAppearCallback40Class;
    obj->vecs[3].vtable = gAppearCallback10Class;
    obj->vecs[2].vtable = gAppearCallback10Class;
    obj->vecs[1].vtable = gAppearCallback10Class;
    obj->vecs[0].vtable = gAppearCallback10Class;
    if (flags & 1)
        heap_free_b(obj);
}

/* Constructor of a camera: its vectors zero, its matrix identity. */
struct T3dCamera *t3d_c_init(struct T3dCamera *camera)
{
    struct Vec3Obj *vec = &camera->vecs[0];

    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &camera->vecs[1];
    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &camera->vecs[2];
    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    vec = &camera->vecs[3];
    vec->vtable = gAppearCallback10Class;
    vec3_zero(vec);
    {
        struct Mat4 *mat = &camera->matrix;

        mat->vtable = gAppearCallback40Class;
        mat4_set_identity(mat);
    }
    return camera;
}

/* Walks the nodes after and below node, which must not be NULL. */
void tree_walk_children(struct T3dNode *node)
{
    if (node->next != NULL)
        tree_walk_children(node->next);
    if (node->child != NULL)
        tree_walk_children(node->child);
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

void mat4_translate_v(struct Mat4 *m, struct Vec3Obj *v)
{
    /* Translates matrix m by the vector v. */
    mat4_apply_translate(m, v->x, v->y, v->z);
}

/* Multiplies m by the rotation given as the angles in v (x, y, z; 256 steps a turn), in the
 * Y, X, Z order of mat4_apply_rotate_yxz. */
void mat4_rotate_yxz_v(struct Mat4 *m, struct Vec3Obj *v)
{
    mat4_apply_rotate_yxz(m, v->x, v->y, v->z);
}

/* Rotates the matrix m by the angles in v (x, y, z); see mat4_apply_rotate_zxy. */
void mat4_rotate_zxy_v(struct Mat4 *m, struct Vec3Obj *v)
{
    mat4_apply_rotate_zxy(m, v->x, v->y, v->z);
}

/* Scales the matrix m by the factors in v (x, y, z), the vector form of mat4_apply_scale. */
void mat4_scale_v(struct Mat4 *m, struct Vec3Obj *v)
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
    product.vtable = gAppearCallback40Class;
    return lhs;
}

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
    dst->vtable = gAppearCallback40Class;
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
    obj->vtable = gAppearCallback40Class;
    if (flags & 1)
        heap_free_b(obj);
}

/* Fills all 16 words of the matrix from the arguments, in order (e0 first, e15 last), and sets its
   callback class to gAppearCallback40Class. Returns the matrix. */
struct Mat4 *mat4_init_words(struct Mat4 *m, s32 e0, s32 e1, s32 e2, s32 e3, s32 e4, s32 e5, s32 e6, s32 e7,
                             s32 e8, s32 e9, s32 e10, s32 e11, s32 e12, s32 e13, s32 e14, s32 e15)
{
    m->vtable = gAppearCallback40Class;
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

/* Copies the 16 entries of matrix src into dst, and tags dst with the Mat4 callback class
 * (gAppearCallback40Class). */
void mat4_clone(struct Mat4 *dst, struct Mat4 *src)
{
    dst->vtable = gAppearCallback40Class;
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

/* Initialises m as an identity matrix with the appearance-matrix class (gAppearCallback40Class) and
 * returns m. */
struct Mat4 *mat4_new_identity(struct Mat4 *m)
{
    m->vtable = gAppearCallback40Class;
    mat4_set_identity(m);
    return m;
}

/* Transforms the point v by the 4x4 matrix m (row-vector form, translation in m[12..14]) and stores the
 * result in dst. The result is built in a temporary first, so dst may be the same as v. */
struct Vec3Obj *vec3_xform_to(struct Vec3Obj *dst, struct Vec3Obj *v, struct Mat4 *m)
{
    struct Vec3Obj result;

    result.vtable = gAppearCallback10Class;
    vec3_zero(&result);
    result.x = v->x * m->m[0] + v->y * m->m[4] + v->z * m->m[8] + m->m[12];
    result.y = v->x * m->m[1] + v->y * m->m[5] + v->z * m->m[9] + m->m[13];
    result.z = v->x * m->m[2] + v->y * m->m[6] + v->z * m->m[10] + m->m[14];
    dst->vtable = gAppearCallback10Class;
    vec3_copy(dst, &result);
    result.vtable = gAppearCallback10Class;
    return dst;
}

/* Transforms the point v by matrix m in place (through a temporary, see vec3_xform_to), and returns v. */
struct Vec3Obj *vec3_xform_inplace(struct Vec3Obj *point, struct Mat4 *matrix)
{
    struct Vec3Obj result;

    vec3_xform_to(&result, point, matrix);
    point->x = result.x;
    point->y = result.y;
    point->z = result.z;
    result.vtable = gAppearCallback10Class;
    return point;
}

/* Scales v to unit length in Q8 (length 0x100): v = v * (0x10000 / |v|) / 0x100. */
void vec3_normalize_q24(struct Vec3Obj *v)
{
    s32 invLength = DIV(0x10000, SQRT(v->x * v->x + v->y * v->y + v->z * v->z));

    v->x = DIV(v->x * invLength, 0x100);
    v->y = DIV(v->y * invLength, 0x100);
    v->z = DIV(v->z * invLength, 0x100);
}

/* Length of a fixed-point 3D vector: the square root (from the game's math routine table) of x*x + y*y +
 * z*z. */
s32 vec3_length(struct Vec3Obj *v)
{
    return SQRT(v->x * v->x + v->y * v->y + v->z * v->z);
}

static inline struct Vec3Obj *vec3_cross_store(struct Vec3Obj *dst, struct Vec3Obj *a, struct Vec3Obj *b)
{
    struct Vec3Obj tmp;
    s32 x = a->y * b->z - a->z * b->y;
    s32 y = a->z * b->x - a->x * b->z;
    s32 z = a->x * b->y - a->y * b->x;

    tmp.vtable = gAppearCallback10Class;
    tmp.x = x;
    tmp.y = y;
    tmp.z = z;
    memcpy(&tmp, &tmp, sizeof tmp);
    dst->x = tmp.x;
    dst->y = tmp.y;
    dst->z = tmp.z;
    tmp.vtable = gAppearCallback10Class;
    return dst;
}

/* v = v x other (cross product, stored back into v); returns v. */
struct Vec3Obj *vec3_cross_self(struct Vec3Obj *v, struct Vec3Obj *other)
{
    return vec3_cross_store(v, v, other);
}

/* dst = a x b (cross product), returns dst. */
struct Vec3Obj *vec3_cross_2(struct Vec3Obj *dst, struct Vec3Obj *a, struct Vec3Obj *b)
{
    return vec3_cross_store(dst, a, b);
}

/* Dot product of two vectors: a . b. */
s32 vec3_dot(struct Vec3Obj *a, struct Vec3Obj *b)
{
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

/* Sets all three components of a vector to zero. */
void vec3_zero(struct Vec3Obj *v)
{
    v->x = 0;
    v->y = 0;
    v->z = 0;
}

/* Scales each component of v by the Q8 factor scale (0x100 = 1.0), in place. */
struct Vec3Obj *vec3_scale_q8(struct Vec3Obj *v, s32 scale)
{
    v->x = DIV(v->x * scale, 0x100);
    v->y = DIV(v->y * scale, 0x100);
    v->z = DIV(v->z * scale, 0x100);
    return v;
}

/* Writes src multiplied by the integer factor scale into dst
 * and returns dst. */
struct Vec3Obj *vec3_scale(struct Vec3Obj *dst, struct Vec3Obj *src, s32 scale)
{
    s32 x = src->x * scale;
    s32 y = src->y * scale;
    s32 z = src->z * scale;

    dst->vtable = gAppearCallback10Class;
    dst->x = x;
    dst->y = y;
    dst->z = z;
    return dst;
}

/* a = a x b (cross product, stored back into a), returns a. A second copy of vec3_cross_self, which the
 * original also has as a separate function. */
struct Vec3Obj *vec3_cross_self_2(struct Vec3Obj *a, struct Vec3Obj *b)
{
    return vec3_cross_store(a, a, b);
}

/* Cross product: dst = a x b. Also sets dst's class pointer (vtable) to the Vec3 class. */
struct Vec3Obj *vec3_cross(struct Vec3Obj *dst, struct Vec3Obj *a, struct Vec3Obj *b)
{
    s32 x = a->y * b->z - a->z * b->y;
    s32 y = a->z * b->x - a->x * b->z;
    s32 z = a->x * b->y - a->y * b->x;

    dst->vtable = gAppearCallback10Class;
    dst->x = x;
    dst->y = y;
    dst->z = z;
    return dst;
}

/* Writes src negated (each component) into dst and returns dst. */
struct Vec3Obj *vec3_neg_to(struct Vec3Obj *dst, struct Vec3Obj *src)
{
    s32 x = -src->x;
    s32 y = -src->y;
    s32 z = -src->z;

    dst->vtable = gAppearCallback10Class;
    dst->x = x;
    dst->y = y;
    dst->z = z;
    return dst;
}

/* a -= b, component by component (the class tag vtable is left alone). */
void vec3_sub_self(struct Vec3Obj *a, struct Vec3Obj *b)
{
    a->x -= b->x;
    a->y -= b->y;
    a->z -= b->z;
}

/* dst = a - b, component by component. Tags dst with the Vec3 class (vtable). Returns dst. */
struct Vec3Obj *vec3_sub_to(struct Vec3Obj *dst, struct Vec3Obj *a, struct Vec3Obj *b)
{
    s32 x = a->x - b->x;
    s32 y = a->y - b->y;
    s32 z = a->z - b->z;

    dst->vtable = gAppearCallback10Class;
    dst->x = x;
    dst->y = y;
    dst->z = z;
    return dst;
}

/* Adds src to dst component-wise: dst += src. */
void vec3_add_self(struct Vec3Obj *dst, struct Vec3Obj *src)
{
    dst->x += src->x;
    dst->y += src->y;
    dst->z += src->z;
}

/* Vector add: dst = a + b (componentwise), sets dst's class word, and returns dst. */
struct Vec3Obj *vec3_add_to_classed(struct Vec3Obj *dst, struct Vec3Obj *a, struct Vec3Obj *b)
{
    s32 x = a->x + b->x;
    s32 y = a->y + b->y;
    s32 z = a->z + b->z;

    dst->vtable = gAppearCallback10Class;
    dst->x = x;
    dst->y = y;
    dst->z = z;
    return dst;
}

/* Copies the x, y and z components of the vector src into dst. */
void vec3_copy(struct Vec3Obj *dst, struct Vec3Obj *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

/* Resets a Vec3's class pointer (vtable) to the callback-10 class. flags bit 0 also frees the vector. */
void obj_callback_10_free(struct Vec3Obj *obj, u32 flags)
{
    obj->vtable = gAppearCallback10Class;
    if (flags & 1)
        heap_free_b(obj);
}

/* Copies the vector src into dst, and tags dst with the Vec3 callback class (gAppearCallback10Class).
 * Returns dst. */
struct Vec3Obj *vec3_clone(struct Vec3Obj *dst, struct Vec3Obj *src)
{
    dst->vtable = gAppearCallback10Class;
    vec3_copy(dst, src);
    return dst;
}

/* Sets v to (x, y, z), tags it with the Vec3 class (gAppearCallback10Class) and returns v. */
struct Vec3Obj *vec3_init(struct Vec3Obj *v, s32 x, s32 y, s32 z)
{
    v->vtable = gAppearCallback10Class;
    v->x = x;
    v->y = y;
    v->z = z;
    return v;
}

/* Sets v to the zero vector and tags it with gAppearCallback10Class (vtable). Returns v. */
struct Vec3Obj *vec3_init_zero(struct Vec3Obj *v)
{
    v->vtable = gAppearCallback10Class;
    vec3_zero(v);
    return v;
}
