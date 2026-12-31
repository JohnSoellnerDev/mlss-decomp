/* A model of triangles drawn as affine sprites, seen from a camera. */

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

/* The same with every face in a colour of its own, shaded by a light (view_model_build) */
struct ViewModel
{
    u16 vertexCount;
    u16 faceCount;
    struct ModelVertex *vertices;
    struct ModelFace *faces;
    u16 tile;
    u8 palette;
    u8 affine;

    s32 angleX;
    s32 angleY;
    s32 angleZ;
    s32 scale;
    s32 scaleZ;

    s32 x;
    s32 y;
    s32 z;

    s32 lightX;
    s32 lightY;
    s32 lightZ;
    s8 shadeLit;  /* shade of a face turned toward the light */
    s8 shadeDark; /* and of one turned away */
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

/* Builds a model from triangles, each with a colour. The vertices they share are kept once. */
struct ViewModel *view_model_build(struct ViewModel *model, struct ModelFace *tris, s32 count, u32 tile,
                                   u32 palette, u32 affine)
{
    const struct Vec3 *verts[32];
    s32 n;
    s32 i;
    s32 j;

    n = 0;
    for (i = 0; i < count; i++)
    {
        model_add_vertex(verts, tris[i].v[0], &n);
        model_add_vertex(verts, tris[i].v[1], &n);
        model_add_vertex(verts, tris[i].v[2], &n);
    }

    model->vertices = heap_alloc_block(1, n << 4, "OBJ3");
    model->faces = heap_alloc_block(1, count << 4, "OBJ3");
    model->faceCount = count;
    model->vertexCount = n;
    model->tile = tile;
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

    model->lightX = 0;
    model->lightY = 160 * ONE_PIXEL;
    model->lightZ = 160 * ONE_PIXEL;
    model->shadeLit = 16;
    model->shadeDark = -16;

    for (j = 0; j < n; j++)
        model->vertices[j].src = verts[j];

    for (j = 0; j < count; j++)
    {
        model->faces[j].v[0] = &model->vertices[model_find_vertex(verts, tris[j].v[0])].pos;
        model->faces[j].v[1] = &model->vertices[model_find_vertex(verts, tris[j].v[1])].pos;
        model->faces[j].v[2] = &model->vertices[model_find_vertex(verts, tris[j].v[2])].pos;
        model->faces[j].tile = tris->tile; /* BUG: all get the colour of the first; tris[j] was meant */
    }

    return model;
}

/* Draws the faces that look at the viewer, each as an affine sprite of a triangle in its own colour,
 * shaded by the light. *colourCount counts the colours and matrices used so far. */
void view_model_draw(struct ViewModel *model, u32 *colourCount)
{
    struct OamNode *oam;
    s32 i;
    struct ModelVertex *vertex;
    u32 colours;
    s32 matrix;
    s32 attr2;
    struct ModelFace *face;
    const struct Vec3 *a;
    const struct Vec3 *b;
    const struct Vec3 *c;
    s32 bx;
    s32 by;
    s32 cx;
    s32 cy;
    s32 abX;
    s32 abY;
    s32 acX;
    s32 acY;
    s32 area;
    s32 pa;
    s32 pb;
    s32 pc;
    s32 pd;
    s32 abZ;
    s32 acZ;
    s32 normalX;
    s32 normalY;
    s32 normalZ;
    s32 lightX;
    s32 lightY;
    s32 lightZ;
    s32 lengths; /* the product of both, squared */
    s32 dot;
    s32 shade;
    u32 color;
    s32 factor;
    u32 addRB;
    u32 addG;
    s32 pos[3];

    oam = gActiveObjList->oamCur;

    for (i = 0; i < model->vertexCount; i++)
    {
        vertex = &model->vertices[i];
        vertex->pos.x = vertex->src->x;
        vertex->pos.y = vertex->src->y;
        vertex->pos.z = vertex->src->z;

        /* Turns a point around the three axes by the angles of a model or mesh */

        s32 *pa = &vertex->pos.y;
        s32 *pb = &vertex->pos.z;
        u8 a = model->angleX / 256;
        if (a != 0)
        {
            s32 a0 = *pa;
            *pa = (a0 * (gCosineTable[a & 0xFF] / 64) - gSineTable[a & 0xFF] / 64 * *pb) / 256;
            *pb = (*pb * (gCosineTable[a & 0xFF] / 64) + gSineTable[a & 0xFF] / 64 * a0) / 256;
        }

        pa = &vertex->pos.z;
        pb = &vertex->pos.x;
        a = model->angleY / 256;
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

    colours = *colourCount;
    matrix = colours + model->affine;
    attr2 = colours * 16 + model->tile + OAM_PALETTE(model->palette) + OAM_PRIORITY(2);

    for (i = 0; i < model->faceCount; i++)
    {
        face = &model->faces[i];
        a = face->v[0];
        b = face->v[1];
        c = face->v[2];
        pos[0] = a->x;
        pos[1] = -a->z;
        pos[2] = a->y;
        bx = b->x;
        by = -b->z;
        cx = c->x;
        cy = -c->z;

        abX = bx - pos[0];
        abY = by - pos[1];
        acX = cx - pos[0];
        acY = cy - pos[1];
        area = (acY * abX - abY * acX) / 256;
        if (area <= 0)
            continue; /* seen from behind */

        /* the sprite: a right triangle of 32 pixels that the matrix turns into this one */
        pos[0] = (bx + cx) / (2 * ONE_PIXEL) - 16;
        pos[1] = (by + cy) / (2 * ONE_PIXEL) - 16;
        pos[0] += model->x / ONE_PIXEL;
        pos[1] += model->y / ONE_PIXEL;
        pos[2] = model->z / ONE_PIXEL;
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);
        if (pos[0] < -32 || pos[1] < -32 || pos[0] > SCREEN_WIDTH + 32 || pos[1] > SCREEN_HEIGHT + 32)
            continue;

        pa = DIV(acY << 13, area);
        if (pa > S16_MAX)
            continue;
        if (pa < -S16_MAX)
            continue;

        pb = DIV((-acX) << 13, area);
        if (pb > S16_MAX)
            continue;
        if (pb < -S16_MAX)
            continue;

        pc = DIV((-abY) << 13, area);
        if (pc > S16_MAX)
            continue;
        if (pc < -S16_MAX)
            continue;

        pd = DIV(abX << 13, area);
        if (pd > S16_MAX)
            continue;
        if (pd < -S16_MAX)
            continue;

        struct OamAffineParams *affine = (struct OamAffineParams *)gSys.oam[gSys.oamBank] + matrix;

        affine->pa = pa;
        affine->pb = pb;
        affine->pc = pc;
        affine->pd = pd;

        /* its colour (the z of the two edges should be differences, not sums) */
        abX = b->x - a->x;
        acX = c->x - a->x;
        abY = b->y - a->y;
        acY = c->y - a->y;
        abZ = b->z + a->z;
        acZ = c->z + a->z;

        normalX = (abY * acZ - acY * abZ) / (128 * 256);
        normalY = (abZ * acX - acZ * abX) / (128 * 256);
        normalZ = (abX * acY - acX * abY) / (128 * 256);
        lightX = (120 * ONE_PIXEL - model->lightX) / 128;
        lightY = (80 * ONE_PIXEL - model->lightY) / 128;
        lightZ = (-model->lightZ) / 128;

        lengths = (normalX * normalX + normalY * normalY + normalZ * normalZ) / 256;
        lengths *= (lightX * lightX + lightY * lightY + lightZ * lightZ) / 256;
        dot = normalX * lightX + normalY * lightY + normalZ * lightZ;
        shade = DIV(dot, gSqrt(lengths));
        shade = (shade + 256) * (model->shadeLit - model->shadeDark) / 512 + model->shadeDark;
        color = face->tile;

        if (shade != 0)
        {
            /* Mixes the colour with black or white: the shade goes from -32 (black) to 32 (white). */
            if (shade < 0)
            {
                factor = shade + 32;
                addRB = 0;
                addG = 0;
            }
            else
            {
                factor = 32 - shade;
                addRB = (shade << 5) | (shade << 15);
                addG = shade << 10;
            }

            u32 redBlue = color & RGB_RED_AND_BLUE;
            u32 green = color & RGB_GREEN;
            color = (((redBlue * factor + addRB) >> 5) & RGB_RED_AND_BLUE) |
                    (((green * factor + addG) >> 5) & RGB_GREEN);
        }

        OBJ_PALETTE(0)[model->palette * 16 + ++colours] = color;

        oam->attr0 = OAM_Y(pos[1]) | OAM_AFFINE_ON;
        oam->attr1 = OAM_X(pos[0]) | OAM_SIZE(2) | OAM_MATRIX(matrix++);
        oam->attr2 = attr2;
        attr2 += 16;
        oam->key = (pos[2] << 14) | (2 << 30);
        oam->attr3 = 0;
        oam = oam->next;
    }

    *colourCount = colours;
    gSys.objPalDirty |= 1 << model->palette;
    gActiveObjList->oamCur = oam;
}

/* flags bit 0: frees the model itself too. */
void view_model_free(struct ViewModel *model, u32 flags)
{
    heap_free(model->vertices);
    heap_free(model->faces);
    if (flags & 1)
        delete model;
}
