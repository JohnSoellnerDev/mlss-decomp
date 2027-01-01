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

/* A model turned and drawn as affine sprites, one for each triangle (spin_model_build) */
struct SpinModel
{
    u16 vertexCount;
    u16 faceCount;
    ModelVertex *vertices;
    u8 palette;
    u8 affine; /* its first OAM matrix */
    u8 fillerA[2];
    ModelFace *faces;

    s32 angleX, angleY, angleZ;
    s32 scale;
    s32 scaleZ;

    s32 x, y, z;
};

/* Adds v to the list of distinct vertices (*count of them so far) unless it is in it already. */
static void model_add_vertex(const Vec3 **verts, const Vec3 *v, s32 *count)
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
SpinModel *spin_model_build(SpinModel *model, ModelFace *tris, s32 count, u32 palette, u32 affine)
{
    const Vec3 *vertList[32];
    s32 vertCount;
    s32 j;

    vertCount = 0;

    for (s32 i = 0; i < count; i++)
    {
        model_add_vertex(vertList, tris[i].v[0], &vertCount);
        model_add_vertex(vertList, tris[i].v[1], &vertCount);
        model_add_vertex(vertList, tris[i].v[2], &vertCount);
    }

    /* space is made for the distinct corners and for the faces */
    model->vertices = heap_alloc_block(HEAP_EWRAM, vertCount << 4, "OBJ3");
    model->faces = heap_alloc_block(HEAP_EWRAM, count << 4, "OBJ3");
    model->faceCount = count;
    model->vertexCount = vertCount;
    model->palette = palette;
    model->affine = affine;

    /* the model starts unturned, at scale 1, in the middle of the screen */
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

    /* each face points at its three vertices and keeps its tile */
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
void spin_model_draw(SpinModel *model, u32 *matrixCount)
{
    OamNode *oam;
    s32 i;
    const Vec3 *a;
    s32 pa;
    s32 pb;

    /* the sprites are written from the list's current place */
    oam = gActiveObjList->oamCur;

    for (i = 0; i < model->vertexCount; i++)
    {
        ModelVertex *vertex = &model->vertices[i];

        /* the corner is copied from the model */
        vertex->pos.x = vertex->src->x;
        vertex->pos.y = vertex->src->y;
        vertex->pos.z = vertex->src->z;
        s32 *pa = &vertex->pos.z;
        s32 *pb = &vertex->pos.x;

        /* the turns: around y, then x, then z */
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

        /* the model is scaled, the depth by its own scale */
        vertex->pos.x = vertex->pos.x * model->scale / 256;
        vertex->pos.y = vertex->pos.y * model->scale / 256;
        vertex->pos.z = vertex->pos.z * model->scaleZ / 256;
    }

    /* the matrices of the faces follow on from the count so far */
    u32 count = *matrixCount;
    s32 matrix = count + model->affine;
    s32 attr2 = OAM_PALETTE(model->palette) + OAM_PRIORITY(2);

    /* each face that looks at the viewer becomes a sprite */
    for (i = 0; i < model->faceCount; i++)
    {
        s32 pos[3];
        ModelFace *face = &model->faces[i];

        a = face->v[0];
        const Vec3 *b = face->v[1];
        const Vec3 *c = face->v[2];
        pos[0] = a->x;

        pos[1] = -a->y;
        pos[2] = a->z;
        s32 bx = b->x;
        s32 by = -b->y;
        s32 cx = c->x;
        s32 cy = -c->y;

        /* a little smaller than they are */
        s32 abX = (bx - pos[0]) * 248 / 256;
        s32 abY = (by - pos[1]) * 248 / 256;
        s32 acX = (cx - pos[0]) * 248 / 256;
        s32 acY = (cy - pos[1]) * 248 / 256;
        s32 area = (acY * abX - abY * acX) / 256;
        if (area <= 0)
            continue; /* seen from behind */

        /* a right triangle of 16 pixels that the matrix turns into this one */
        pos[0] = ((bx + cx + ONE_PIXEL) / (2 * ONE_PIXEL)) - 16;
        pos[1] = ((by + cy + ONE_PIXEL) / (2 * ONE_PIXEL)) - 16;
        pos[0] += (model->x + 0x80) / ONE_PIXEL;
        pos[1] += (model->y + 0x80) / ONE_PIXEL;
        pos[2] = (model->z + 0x80) / ONE_PIXEL;
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);

        /* faces off the screen are left out */
        if (pos[0] < -16 || pos[1] < -16 || pos[0] > SCREEN_WIDTH + 16 || pos[1] > SCREEN_HEIGHT + 16)
            continue;

        /* the matrix of the face, if its values fit */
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

        s32 pc = DIV((-abY) << 12, area);
        if (pc > S16_MAX)
            continue;
        if (pc < -S16_MAX)
            continue;

        s32 pd = DIV(abX << 12, area);
        if (pd > S16_MAX)
            continue;
        if (pd < -S16_MAX)
            continue;

        /* the matrix goes into the slot for this face */
        OamAffineParams *affine = &gSys.affine[gSys.oamBank][matrix];
        affine->pa = pa;
        affine->pb = pb;
        affine->pc = pc;
        affine->pd = pd;

        /* the sprite is written into the list */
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
void spin_model_free(SpinModel *model, u32 flags)
{
    heap_free(model->vertices);
    heap_free(model->faces);
    if (flags & 1)
        delete model;
}
