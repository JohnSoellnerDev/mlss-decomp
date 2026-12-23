/* agbcc: -fno-builtin */
/* Models made of a tree of nodes, each with a matrix of its own. */

#include <string.h>
#include "global.h"
#include "gfx/t3d_model.h"
#include "math/matrix.h"
#include "math/vec3.h"
#include "system/heap.h"
#include "system/ram_routines.h"

static inline void vector_clear(struct Vector *v)
{
    v->x = 0;
    v->y = 0;
    v->z = 0;
}

/* Copies the number of a vertex. */
static inline s32 t3d_copy_index2(u16 *dst, const vu16 *src)
{
    *dst = *src;
    return *src;
}

/* The parts of the constructor and the destructor of a vector */
static inline void vector_construct(struct Vector *v)
{
    v->vtable = gVectorClass;
    vector_zero(v);
}

static inline void vector_set_class(struct Vector *v)
{
    v->vtable = gVectorClass;
}

static inline void vector_set_xform(struct Vector *dst, struct Vector *v, struct Mat4 *m)
{
    dst->x = v->x * m->m[0] + v->y * m->m[4] + v->z * m->m[8] + m->m[12];
    dst->y = v->x * m->m[1] + v->y * m->m[5] + v->z * m->m[9] + m->m[13];
    dst->z = v->x * m->m[2] + v->y * m->m[6] + v->z * m->m[10] + m->m[14];
}

/* A new vector: v * m */
static inline void vector_init_xform(struct Vector *dst, struct Vector *v, struct Mat4 *m)
{
    vector_construct(dst);
    vector_set_xform(dst, v, m);
}

static inline void vector_assign(struct Vector *dst, struct Vector *src)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

/* Constructor of a node: no relatives, no vertices, and all its vectors zero. Returns node. */
struct T3dNode *t3d_node_init(struct T3dNode *node)
{
    struct Vector *scale = &node->scale;
    struct Vector *rot;
    struct Vector *pos;
    struct Mat4 *m;

    scale->vtable = gVectorClass;
    vector_zero(scale);
    rot = &node->rot;
    rot->vtable = gVectorClass;
    vector_zero(rot);
    pos = &node->pos;
    pos->vtable = gVectorClass;
    vector_zero(pos);
    m = &node->local;
    m->vtable = gMat4Class;
    mat4_set_identity(m);
    m = &node->world;
    m->vtable = gMat4Class;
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
    struct Vector *rot;
    struct Vector *pos;
    struct Vector *scale;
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
            ((struct T3dVertex *)end)->normal.vtable = gVectorClass;
            ((struct T3dVertex *)end)->pos.vtable = gVectorClass;
        }
        heap_delete_array((u8 *)*verticesSlot - 4);
        *verticesSlot = NULL;
    }
    block = (u8 *)*facesSlot;
    if (block != NULL)
    {
        end = block + ((u32 *)block)[-1] * sizeof(struct T3dFace);
        while (*(void **)facesSlot != end)
        {
            end -= sizeof(struct T3dFace);
            ((struct T3dFace *)end)->normal.vtable = gVectorClass;
        }
        heap_delete_array((u8 *)*facesSlot - 4);
        *facesSlot = NULL;
    }
    world->vtable = gMat4Class;
    local->vtable = gMat4Class;
    pos->vtable = gVectorClass;
    rot->vtable = gVectorClass;
    scale->vtable = gVectorClass;
    if (flags & 1)
        heap_delete(node);
}

extern const u8 gHeapTagT3dv[];
extern const u8 gHeapTagT3dp[];

/* Gives a node its vertices and faces, and works out the normals: of a face from its corners, of a vertex as
 * the mean of its faces' normals. */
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
    node->vertices = heap_alloc_block(1, nVerts * sizeof(struct T3dVertex), gHeapTagT3dv);
    for (i = 0; i < node->vertexCount; i++)
    {
        node->vertices[i].pos.x = ((s32 *)verts[i])[0];
        node->vertices[i].pos.y = ((s32 *)verts[i])[1];
        node->vertices[i].pos.z = ((s32 *)verts[i])[2];
        vector_clear(&node->vertices[i].normal);
        node->vertices[i].faceCount = 0;
    }
    node->faceCount = nFaces;
    node->faces = heap_alloc_block(1, nFaces * sizeof(struct T3dFace), gHeapTagT3dp);
    for (i = 0; i < node->faceCount; i++)
    {
        node->faces[i].extra = faces[i][3];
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

/* Works out the matrices of a node, its siblings and all below it, and puts its vertices onto the screen. The
 * tree is drawn nowhere: the game has no 3D models. */
void t3d_node_update(struct T3dNode *node, struct Mat4 *m)
{
    struct Vector p;

    union
    {
        struct Mat4 world;

        struct
        {
            struct Vector ret;
            struct Vector tmp;
        } v;
    } t;
    struct Mat4 *local;
    struct Vector *v;
    s32 i;
    struct T3dNode *child;
    s32 *count;
    s32 n;

    p.vtable = gVectorClass;
    vector_zero(&p);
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

        vector_init_xform(&t.v.tmp, &node->vertices[i].pos, &node->world);
        vector_set_class(&t.v.ret);
        vector_copy(&t.v.ret, &t.v.tmp);
        vector_set_class(&t.v.tmp);
        memcpy(&t.v.ret, &t.v.ret, sizeof t.v.ret);
        vector_assign(&p, &t.v.ret);
        vector_set_class(&t.v.ret);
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
    p.vtable = gVectorClass;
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
    struct Vector *vec;
    struct Mat4 *matrix;
    struct Mat4 *lightMatrix;

    modelMat->vtable = gMat4Class;
    mat4_set_identity(modelMat);

    camera = heap_new(sizeof(struct T3dCamera), 1, gHeapTagT3dc, 0);
    vec = &camera->vecs[0];
    vec->vtable = gVectorClass;
    vector_zero(vec);
    vec = &camera->vecs[1];
    vec->vtable = gVectorClass;
    vector_zero(vec);
    vec = &camera->vecs[2];
    vec->vtable = gVectorClass;
    vector_zero(vec);
    vec = &camera->vecs[3];
    vec->vtable = gVectorClass;
    vector_zero(vec);
    matrix = &camera->matrix;
    matrix->vtable = gMat4Class;
    mat4_set_identity(matrix);
    model->camera = camera;

    light = heap_new(sizeof(struct T3dLight), 1, gHeapTagT3dl, 0);
    vec = &light->vecs[0];
    vec->vtable = gVectorClass;
    vector_zero(vec);
    vec = &light->vecs[1];
    vec->vtable = gVectorClass;
    vector_zero(vec);
    vec = &light->vecs[2];
    vec->vtable = gVectorClass;
    vector_zero(vec);
    lightMatrix = &light->matrix;
    lightMatrix->vtable = gMat4Class;
    mat4_set_identity(lightMatrix);
    model->light = light;

    model->nodeCount = 0;
    model->root = NEW(t3d_node_init(heap_new(sizeof(struct T3dNode), 1, gHeapTagT3df, 0)));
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

        matrix->vtable = gMat4Class;
        camera->vecs[3].vtable = gVectorClass;
        camera->vecs[2].vtable = gVectorClass;
        camera->vecs[1].vtable = gVectorClass;
        camera->vecs[0].vtable = gVectorClass;
        heap_delete(camera);
        model->camera = NULL;
    }
    light = model->light;
    if (light != NULL)
    {
        struct Mat4 *lightMatrix = &light->matrix;

        lightMatrix->vtable = gMat4Class;
        light->vecs[2].vtable = gVectorClass;
        light->vecs[1].vtable = gVectorClass;
        light->vecs[0].vtable = gVectorClass;
        heap_delete(light);
        model->light = NULL;
    }
    if (model->root != NULL)
    {
        t3d_node_free(model->root, 3);
        model->nodeCount = 0;
        model->root = NULL;
    }
    model->matrix.vtable = gMat4Class;
    if (flags & 1)
        heap_delete(model);
}

/* Updates the model's nodes: their matrices start from the camera's, or from the identity without a
 * camera. */
void t3d_model_update(struct T3dModel *model)
{
    struct Mat4 base;
    struct Mat4 *src;

    base.vtable = gMat4Class;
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
    base.vtable = gMat4Class;
}

/* Walks the nodes below the model's root, which does nothing. */
void t3d_model_walk(struct T3dModel *model)
{
    struct T3dNode *node = model->root;

    if (node != NULL)
    {
        if (node->next != NULL)
            t3d_node_walk(node->next);
        if (node->child != NULL)
            t3d_node_walk(node->child);
    }
}

/* Adds node as the last child of the tree's root (or as the root when the tree is empty) and counts it. */
void t3d_model_add_node(struct T3dModel *model, struct T3dNode *node)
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
            while (cur->next != NULL)
                cur = cur->next;
            cur->next = node;
            node->parent = cur->parent;
        }
    }
    model->nodeCount++;
}

/* A light has nothing to free. */
void t3d_light_free(void)
{
}

/* Destructor of a light. Bit 0 of flags frees it. */
void t3d_light_destroy(struct T3dLight *obj, u32 flags)
{
    s32 i;
    struct Mat4 *matrix = &obj->matrix;

    matrix->vtable = gMat4Class;
    for (i = 2; i >= 0; i--)
        obj->vecs[i].vtable = gVectorClass;
    if (flags & 1)
        heap_delete(obj);
}

/* Constructor of a light: its vectors zero, its matrix identity. */
struct T3dLight *t3d_light_init(struct T3dLight *obj)
{
    struct Vector *vec = &obj->vecs[0];
    struct Mat4 *mat;

    vec->vtable = gVectorClass;
    vector_zero(vec);
    vec = &obj->vecs[1];
    vec->vtable = gVectorClass;
    vector_zero(vec);
    vec = &obj->vecs[2];
    vec->vtable = gVectorClass;
    vector_zero(vec);
    mat = &obj->matrix;

    mat->vtable = gMat4Class;
    mat4_set_identity(mat);
    return obj;
}

/* A camera has nothing to free. */
void t3d_camera_free(void)
{
}

/* Destructor of a camera. Bit 0 of flags frees it. */
void t3d_camera_destroy(struct T3dCamera *obj, u32 flags)
{
    s32 i;
    struct Mat4 *matrix = &obj->matrix;

    matrix->vtable = gMat4Class;
    for (i = 3; i >= 0; i--)
        obj->vecs[i].vtable = gVectorClass;
    if (flags & 1)
        heap_delete(obj);
}

/* Constructor of a camera: its vectors zero, its matrix identity. */
struct T3dCamera *t3d_camera_init(struct T3dCamera *camera)
{
    struct Vector *vec = &camera->vecs[0];
    struct Mat4 *mat;

    vec->vtable = gVectorClass;
    vector_zero(vec);
    vec = &camera->vecs[1];
    vec->vtable = gVectorClass;
    vector_zero(vec);
    vec = &camera->vecs[2];
    vec->vtable = gVectorClass;
    vector_zero(vec);
    vec = &camera->vecs[3];
    vec->vtable = gVectorClass;
    vector_zero(vec);
    mat = &camera->matrix;

    mat->vtable = gMat4Class;
    mat4_set_identity(mat);
    return camera;
}

/* Walks the nodes after and below node, which must not be NULL. */
void t3d_node_walk(struct T3dNode *node)
{
    if (node->next != NULL)
        t3d_node_walk(node->next);
    if (node->child != NULL)
        t3d_node_walk(node->child);
}
