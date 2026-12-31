/* A model of triangles drawn as affine sprites, which spins. */

#include "global.h"
#include "battle/battle_engine.h"
#include "effect/model_defs.h"
#include "effect/models.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vec.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"

/* A vertex of a model: its position as drawn, worked out from the one of the source triangles */
struct ModelVertex
{
    struct Vec3 pos;
    const struct Vec3 *src;
};

/* A triangle of a model: its corners (in the source triangles the positions, in the built model the pos of
 * its vertices) and the tile or colour it is drawn with */
struct ModelFace
{
    const struct Vec3 *v[3];
    u16 tile;
    u16 filler;
};

/* A model turned and drawn as affine sprites, one for each triangle (spin_model_build) */
struct SpinModel
{
    u16 vertexCount;
    u16 faceCount;
    struct ModelVertex *vertices;
    u8 palette;
    u8 affine; /* its first OAM matrix */
    u8 fillerA[2];
    struct ModelFace *faces;

    s32 angleX;
    s32 angleY;
    s32 angleZ;
    s32 scale;
    s32 scaleZ;

    s32 x;
    s32 y;
    s32 z;
};

/* Adds v to the list of distinct vertices (*count of them so far) unless it is in it already. */
static void model_add_vertex(const struct Vec3 **verts, const struct Vec3 *v, s32 *count)
{
    s32 i;

    for (i = 0;; i++)
    {
        if (i == *count)
        {
            verts[*count] = v;
            (*count)++;
            return;
        }

        if (verts[i] == v)
            return;
    }
}

/* Builds a model from triangles, each with a tile. The vertices they share are kept once. */
struct SpinModel *spin_model_build(struct SpinModel *model, struct ModelFace *tris, s32 count, u32 palette,
                                   u32 affine)
{
    const struct Vec3 *vertList[32];
    s32 vertCount;
    s32 i;
    s32 j;

    vertCount = 0;
    for (i = 0; i < count; i++)
    {
        model_add_vertex(vertList, tris[i].v[0], &vertCount);
        model_add_vertex(vertList, tris[i].v[1], &vertCount);
        model_add_vertex(vertList, tris[i].v[2], &vertCount);
    }

    model->vertices = heap_alloc_block(1, vertCount << 4, "OBJ3");
    model->faces = heap_alloc_block(1, count << 4, "OBJ3");
    model->faceCount = count;
    model->vertexCount = vertCount;
    model->palette = palette;
    model->affine = affine;

    model->angleX = 0;
    model->angleY = 0;
    model->angleZ = 0;
    model->scale = 0x100;
    model->scaleZ = 0x100;

    model->x = 120 * ONE_PIXEL;
    model->y = 80 * ONE_PIXEL;
    model->z = 0;

    for (j = 0; j < vertCount; j++)
        model->vertices[j].src = vertList[j];

    for (j = 0; j < count; j++)
    {
        model->faces[j].v[0] = &model->vertices[model_find_vertex(vertList, tris[j].v[0])].pos;
        model->faces[j].v[1] = &model->vertices[model_find_vertex(vertList, tris[j].v[1])].pos;
        model->faces[j].v[2] = &model->vertices[model_find_vertex(vertList, tris[j].v[2])].pos;
        model->faces[j].tile = tris[j].tile;
    }

    return model;
}

/* Draws the faces that look at the viewer, each as an affine sprite. */
void spin_model_draw(struct SpinModel *model, u32 *matrixCount)
{
    struct OamNode *oam;
    s32 i;
    u32 count;
    s32 matrix;
    s32 attr2;
    struct ModelFace *face;
    s32 abX;
    s32 abY;
    s32 acX;
    s32 acY;
    s32 area;
    struct ModelVertex *vertex;
    const struct Vec3 *a;
    const struct Vec3 *b;
    const struct Vec3 *c;
    s32 bx;
    s32 by;
    s32 cx;
    s32 cy;
    s32 pa;
    s32 pb;
    s32 pc;
    s32 pd;
    s32 pos[3];

    oam = gActiveObjList->oamCur;

    for (i = 0; i < model->vertexCount; i++)
    {
        vertex = &model->vertices[i];
        vertex->pos.x = vertex->src->x;
        vertex->pos.y = vertex->src->y;
        vertex->pos.z = vertex->src->z;

        s32 *pa = &vertex->pos.z;
        s32 *pb = &vertex->pos.x;
        u8 a = model->angleY / 256;
        if (a != 0)
        {
            s32 a0 = *pa;
            *pa = (a0 * (gCosineTable[a & 0xFF] / 64) - gSineTable[a & 0xFF] / 64 * *pb) / 256;
            *pb = (*pb * (gCosineTable[a & 0xFF] / 64) + gSineTable[a & 0xFF] / 64 * a0) / 256;
        }

        pa = &vertex->pos.y;
        pb = &vertex->pos.z;
        a = model->angleX / 256;
        if (a != 0)
        {
            s32 a0 = *pa;
            *pa = (a0 * (gCosineTable[a & 0xFF] / 64) - gSineTable[a & 0xFF] / 64 * *pb) / 256;
            *pb = (*pb * (gCosineTable[a & 0xFF] / 64) + gSineTable[a & 0xFF] / 64 * a0) / 256;
        }

        pa = &vertex->pos.x;
        pb = &vertex->pos.y;
        a = model->angleZ / 256;
        if (a != 0)
        {
            s32 a0 = *pa;
            *pa = (a0 * (gCosineTable[a & 0xFF] / 64) - gSineTable[a & 0xFF] / 64 * *pb) / 256;
            *pb = (*pb * (gCosineTable[a & 0xFF] / 64) + gSineTable[a & 0xFF] / 64 * a0) / 256;
        }

        vertex->pos.x = vertex->pos.x * model->scale / 256;
        vertex->pos.y = vertex->pos.y * model->scale / 256;
        vertex->pos.z = vertex->pos.z * model->scaleZ / 256;
    }

    count = *matrixCount;
    matrix = count + model->affine;
    attr2 = OAM_PALETTE(model->palette) + OAM_PRIORITY(2);

    for (i = 0; i < model->faceCount; i++)
    {
        face = &model->faces[i];
        a = face->v[0];
        b = face->v[1];
        c = face->v[2];
        pos[0] = a->x;
        pos[1] = -a->y;
        pos[2] = a->z;
        bx = b->x;
        by = -b->y;
        cx = c->x;
        cy = -c->y;

        /* a little smaller than they are */
        abX = (bx - pos[0]) * 248 / 256;
        abY = (by - pos[1]) * 248 / 256;
        acX = (cx - pos[0]) * 248 / 256;
        acY = (cy - pos[1]) * 248 / 256;
        area = (acY * abX - abY * acX) / 256;
        if (area <= 0)
            continue; /* seen from behind */

        /* a right triangle of 16 pixels that the matrix turns into this one */
        pos[0] = ((bx + cx + ONE_PIXEL) / (2 * ONE_PIXEL)) - 16;
        pos[1] = ((by + cy + ONE_PIXEL) / (2 * ONE_PIXEL)) - 16;
        pos[0] += (model->x + 0x80) / ONE_PIXEL;
        pos[1] += (model->y + 0x80) / ONE_PIXEL;
        pos[2] = (model->z + 0x80) / ONE_PIXEL;
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);
        if (pos[0] < -16 || pos[1] < -16 || pos[0] > SCREEN_WIDTH + 16 || pos[1] > SCREEN_HEIGHT + 16)
            continue;

        pa = DIV(acY << 12, area);
        if (pa > S16_MAX)
            continue;
        if (pa < -S16_MAX)
            continue;

        pb = DIV((-acX) << 12, area);
        if (pb > S16_MAX)
            continue;
        if (pb < -S16_MAX)
            continue;

        pc = DIV((-abY) << 12, area);
        if (pc > S16_MAX)
            continue;
        if (pc < -S16_MAX)
            continue;

        pd = DIV(abX << 12, area);
        if (pd > S16_MAX)
            continue;
        if (pd < -S16_MAX)
            continue;

        struct OamAffineParams *affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + matrix;

        affine->pa = pa;
        affine->pb = pb;
        affine->pc = pc;
        affine->pd = pd;

        oam->attr0 = OAM_Y(pos[1]) | OAM_AFFINE_DOUBLE;
        oam->attr1 = OAM_X(pos[0]) | OAM_SIZE(1) | OAM_MATRIX(matrix);
        matrix++;
        oam->attr2 = attr2 | face->tile;
        oam->key = (pos[2] << 14) | (2 << 30);
        oam->attr3 = 0;
        oam = oam->next;
    }

    *matrixCount = count; /* the same as before: the matrices used aren't counted */
    gSys.objPalDirty |= 1 << model->palette;
    gActiveObjList->oamCur = oam;
}

/* flags bit 0: frees the model itself too. */
void spin_model_free(struct SpinModel *model, u32 flags)
{
    heap_free(model->vertices);
    heap_free(model->faces);
    if (flags & 1)
        delete model;
}
