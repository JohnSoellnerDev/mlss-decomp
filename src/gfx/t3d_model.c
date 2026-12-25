/* agbcc: -fno-builtin */
/* Models made of a tree of nodes, each with a matrix of its own. */

#include <string.h>

#include "global.h"
#include "gfx/t3d_model.h"
#include "math/matrix.h"
#include "math/vec3.h"
#include "struct/vec.h"
#include "system/heap.h"
#include "system/ram_routines.h"

static inline void vector_clear(struct Vector *v)
{
    v->x = 0;
    v->y = 0;
    v->z = 0;
}

/* The start of every constructor */
static inline void vector_set_class(struct Vector *v)
{
    v->vtable = gVectorClass;
}

/* dst = v * m */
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

/* The transformations by a vector */
static inline void mat4_scale_by(struct Mat4 *m, struct Vector *v)
{
    mat4_apply_scale(m, v->x, v->y, v->z);
}

static inline void mat4_rotate_by(struct Mat4 *m, struct Vector *v)
{
    mat4_apply_rotate_zxy(m, v->x, v->y, v->z);
}

static inline void mat4_translate_by(struct Mat4 *m, struct Vector *v)
{
    mat4_apply_translate(m, v->x, v->y, v->z);
}

/* `new` of an array whose elements have a destructor puts their number in front of it, for `delete`. */
#define NEW_ARRAY_COUNT(array) (((u32 *)(array))[-1])
#define NEW_ARRAY_BLOCK(array) ((u32 *)(array) - 1)

/* Constructor of a node: no relatives, no vertices, and all its vectors zero. Returns node. */
struct T3dNode *t3d_node_init(struct T3dNode *node)
{
    vector_construct(&node->scale);
    vector_construct(&node->rot);
    vector_construct(&node->pos);
    mat4_construct(&node->local);
    mat4_construct(&node->world);

    node->parent = NULL;
    node->next = NULL;
    node->child = NULL;
    vector_clear(&node->scale);
    vector_clear(&node->rot);
    vector_clear(&node->pos);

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

    if (node->vertices != NULL)
    {
        struct T3dVertex *vertex = node->vertices + NEW_ARRAY_COUNT(node->vertices);

        while (node->vertices != vertex)
        {
            vertex--;
            vector_destruct(&vertex->normal);
            vector_destruct(&vertex->pos);
        }

        heap_delete_array(NEW_ARRAY_BLOCK(node->vertices));
        node->vertices = NULL;
    }

    if (node->faces != NULL)
    {
        struct T3dFace *face = node->faces + NEW_ARRAY_COUNT(node->faces);

        while (node->faces != face)
        {
            face--;
            vector_destruct(&face->normal);
        }

        heap_delete_array(NEW_ARRAY_BLOCK(node->faces));
        node->faces = NULL;
    }

    mat4_destruct(&node->world);
    mat4_destruct(&node->local);
    vector_destruct(&node->pos);
    vector_destruct(&node->rot);
    vector_destruct(&node->scale);

    if (flags & 1)
        heap_delete(node);
}

extern const u8 gHeapTagT3dv[];
extern const u8 gHeapTagT3dp[];

/* The vertices come as a list of addresses, which the compiler reads again for each coordinate. */
#define VERTEX_POS(vertices, i) ((const struct Vec3 *)(vertices)[i])

/* Gives a node its vertices and faces, and works out the normals: of a face from its corners, of a vertex as
 * the mean of its faces' normals. */
void t3d_load_nodes(struct T3dNode *node, s32 vertexCount, const u32 *vertices, s32 faceCount,
                    const u16 *const *faces)
{
    s32 i;
    s32 abX;
    s32 abY;
    s32 abZ;
    s32 bcX;
    s32 bcY;
    s32 bcZ;
    s32 normalX;
    s32 normalY;
    s32 normalZ;
    s32 length;
    s32 count;

    node->vertexCount = vertexCount;
    node->vertices = heap_alloc_block(1, vertexCount * sizeof(struct T3dVertex), gHeapTagT3dv);

    for (i = 0; i < node->vertexCount; i++)
    {
        node->vertices[i].pos.x = VERTEX_POS(vertices, i)->x;
        node->vertices[i].pos.y = VERTEX_POS(vertices, i)->y;
        node->vertices[i].pos.z = VERTEX_POS(vertices, i)->z;
        vector_clear(&node->vertices[i].normal);
        node->vertices[i].faceCount = 0;
    }

    node->faceCount = faceCount;
    node->faces = heap_alloc_block(1, faceCount * sizeof(struct T3dFace), gHeapTagT3dp);

    for (i = 0; i < node->faceCount; i++)
    {
        u16 a;
        u16 b;
        u16 c;

        node->faces[i].extra = faces[i][3];
        a = node->faces[i].idx[0] = faces[i][0];
        b = node->faces[i].idx[1] = faces[i][1];
        c = node->faces[i].idx[2] = faces[i][2];

        abX = node->vertices[b].pos.x - node->vertices[a].pos.x;
        abY = node->vertices[b].pos.y - node->vertices[a].pos.y;
        abZ = node->vertices[b].pos.z - node->vertices[a].pos.z;
        bcX = node->vertices[c].pos.x - node->vertices[b].pos.x;
        bcY = node->vertices[c].pos.y - node->vertices[b].pos.y;
        bcZ = node->vertices[c].pos.z - node->vertices[b].pos.z;

        normalX = abY * bcZ - abZ * bcY;
        normalY = abZ * bcX - abX * bcZ;
        normalZ = abX * bcY - abY * bcX;
        length = SQRT(normalX * normalX + normalY * normalY + normalZ * normalZ);
        normalX /= length;
        normalY /= length;
        normalZ /= length;

        node->faces[i].normal.x = normalX;
        node->faces[i].normal.y = normalY;
        node->faces[i].normal.z = normalZ;

        node->vertices[a].normal.x += normalX;
        node->vertices[a].normal.y += normalY;
        node->vertices[a].normal.z += normalZ;
        node->vertices[a].faceCount++;
        node->vertices[b].normal.x += normalX;
        node->vertices[b].normal.y += normalY;
        node->vertices[b].normal.z += normalZ;
        node->vertices[b].faceCount++;
        node->vertices[c].normal.x += normalX;
        node->vertices[c].normal.y += normalY;
        node->vertices[c].normal.z += normalZ;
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
void t3d_node_update(struct T3dNode *node, struct Mat4 *parent)
{
    struct Vector pos;

    union
    {
        struct Mat4 world;

        struct
        {
            struct Vector moved;
            struct Vector product;
        } v;
    } temp;
    struct Mat4 *local;
    s32 i;

    vector_construct(&pos);
    local = &node->local;
    mat4_load_identity(local);
    mat4_scale_by(local, &node->scale);
    mat4_rotate_by(local, &node->rot);
    mat4_translate_by(local, &node->pos);
    mat4_mul(&temp.world, local, parent);
    mat4_copy_temp(&node->world, &temp.world);

    for (i = 0; i < node->vertexCount; i++)
    {
        s32 scale;

        /* pos = vertex * world: the operator returns a copy of its result */
        vector_init_xform(&temp.v.product, &node->vertices[i].pos, &node->world);
        vector_set_class(&temp.v.moved);
        vector_copy(&temp.v.moved, &temp.v.product);
        vector_destruct(&temp.v.product);
        memcpy(&temp.v.moved, &temp.v.moved, sizeof temp.v.moved);
        vector_assign(&pos, &temp.v.moved);
        vector_destruct(&temp.v.moved);

        scale = DIV(400, pos.z);
        node->vertices[i].screenX = pos.x * scale + SCREEN_WIDTH / 2;
        node->vertices[i].screenY = SCREEN_HEIGHT / 2 - pos.y * scale;
    }

    for (i = 0; i < node->faceCount; i++)
    {
        u16 a = node->faces[i].idx[0];
        u16 b = node->faces[i].idx[1];
        u16 c = node->faces[i].idx[2];

        node->faces[i].flags = 0;

        if (node->vertices[a].pos.z < 0 || node->vertices[b].pos.z < 0 || node->vertices[c].pos.z < 0)
        {
            node->faces[i].flags |= T3D_FACE_HIDDEN;
        }
        else if ((node->vertices[a].screenX - node->vertices[b].screenX) *
                         (node->vertices[c].screenY - node->vertices[a].screenY) -
                     (node->vertices[a].screenY - node->vertices[b].screenY) *
                         (node->vertices[c].screenX - node->vertices[a].screenX) >
                 0)
        {
            node->faces[i].flags |= T3D_FACE_HIDDEN;
        }
        else
        {
            node->faces[i].depth =
                (node->vertices[a].pos.z + node->vertices[b].pos.z + node->vertices[c].pos.z) << 8;
        }
    }

    if (node->next != NULL)
        t3d_node_update(node->next, &node->world); /* BUG: a sibling should start from `parent`, too */
    if (node->child != NULL)
        t3d_node_update(node->child, &node->world);
    vector_destruct(&pos);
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

    mat4_construct(modelMat);
    camera = heap_new(sizeof(struct T3dCamera), 1, gHeapTagT3dc, 0);
    vector_construct(&camera->vecs[0]);
    vector_construct(&camera->vecs[1]);
    vector_construct(&camera->vecs[2]);
    vector_construct(&camera->vecs[3]);
    mat4_construct(&camera->matrix);
    model->camera = camera;

    light = heap_new(sizeof(struct T3dLight), 1, gHeapTagT3dl, 0);
    vector_construct(&light->vecs[0]);
    vector_construct(&light->vecs[1]);
    vector_construct(&light->vecs[2]);
    mat4_construct(&light->matrix);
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
        mat4_destruct(&camera->matrix);
        vector_destruct(&camera->vecs[3]);
        vector_destruct(&camera->vecs[2]);
        vector_destruct(&camera->vecs[1]);
        vector_destruct(&camera->vecs[0]);
        heap_delete(camera);
        model->camera = NULL;
    }

    light = model->light;
    if (light != NULL)
    {
        mat4_destruct(&light->matrix);
        vector_destruct(&light->vecs[2]);
        vector_destruct(&light->vecs[1]);
        vector_destruct(&light->vecs[0]);
        heap_delete(light);
        model->light = NULL;
    }

    if (model->root != NULL)
    {
        t3d_node_free(model->root, 3);
        model->nodeCount = 0;
        model->root = NULL;
    }

    mat4_destruct(&model->matrix);
    if (flags & 1)
        heap_delete(model);
}

/* Updates the model's nodes: their matrices start from the camera's, or from the identity without a
 * camera. */
void t3d_model_update(struct T3dModel *model)
{
    struct Mat4 base;

    mat4_construct(&base);
    mat4_load_identity(&base);
    if (model->camera != NULL)
        mat4_assign(&base, &model->camera->matrix);
    if (model->root != NULL)
        t3d_node_update(model->root, &base);
    mat4_destruct(&base);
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
    if (model->root == NULL)
    {
        model->root = node;
        node->parent = NULL;
    }
    else
    {
        struct T3dNode *last = model->root->child;

        if (last == NULL)
        {
            model->root->child = node;
            model->root->child->parent = model->root;
        }
        else
        {
            while (last->next != NULL)
                last = last->next;

            last->next = node;
            node->parent = last->parent;
        }
    }

    model->nodeCount++;
}

/* A light has nothing to free. */
void t3d_light_free(void)
{
}

/* Destructor of a light. Bit 0 of flags frees it. */
void t3d_light_destroy(struct T3dLight *light, u32 flags)
{
    s32 i;

    mat4_destruct(&light->matrix);

    for (i = 2; i >= 0; i--)
        vector_destruct(&light->vecs[i]);

    if (flags & 1)
        heap_delete(light);
}

/* Constructor of a light: its vectors zero, its matrix identity. */
struct T3dLight *t3d_light_init(struct T3dLight *light)
{
    vector_construct(&light->vecs[0]);
    vector_construct(&light->vecs[1]);
    vector_construct(&light->vecs[2]);
    mat4_construct(&light->matrix);

    return light;
}

/* A camera has nothing to free. */
void t3d_camera_free(void)
{
}

/* Destructor of a camera. Bit 0 of flags frees it. */
void t3d_camera_destroy(struct T3dCamera *camera, u32 flags)
{
    s32 i;

    mat4_destruct(&camera->matrix);

    for (i = 3; i >= 0; i--)
        vector_destruct(&camera->vecs[i]);

    if (flags & 1)
        heap_delete(camera);
}

/* Constructor of a camera: its vectors zero, its matrix identity. */
struct T3dCamera *t3d_camera_init(struct T3dCamera *camera)
{
    vector_construct(&camera->vecs[0]);
    vector_construct(&camera->vecs[1]);
    vector_construct(&camera->vecs[2]);
    vector_construct(&camera->vecs[3]);
    mat4_construct(&camera->matrix);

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
