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

/* The same with every face in a colour of its own, shaded by a light (view_model_build) */
struct ViewModel
{
    u16 vertexCount;
    u16 faceCount;
    ModelVertex *vertices;
    ModelFace *faces;
    u16 tile;
    u8 palette;
    u8 affine;

    s32 angleX, angleY, angleZ;
    s32 scale;
    s32 scaleZ;

    s32 x, y, z;

    s32 lightX, lightY, lightZ;
    s8 shadeLit;  /* shade of a face turned toward the light */
    s8 shadeDark; /* and of one turned away */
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

/* Builds a model from triangles, each with a colour. The vertices they share are kept once. */
ViewModel *view_model_build(ViewModel *model, ModelFace *tris, s32 count, u32 tile, u32 palette, u32 affine)
{
    const Vec3 *verts[32];
    s32 n;
    s32 j;

    n = 0;

    /* the corners of the triangles are collected, shared ones once */
    for (s32 i = 0; i < count; i++)
    {
        model_add_vertex(verts, tris[i].v[0], &n);
        model_add_vertex(verts, tris[i].v[1], &n);
        model_add_vertex(verts, tris[i].v[2], &n);
    }

    /* room for the corners and the faces */
    model->vertices = heap_alloc_block(HEAP_EWRAM, n << 4, "OBJ3");
    model->faces = heap_alloc_block(HEAP_EWRAM, count << 4, "OBJ3");
    model->faceCount = count;
    model->vertexCount = n;
    model->tile = tile;
    model->palette = palette;
    model->affine = affine;

    /* the model starts without a turn, at normal size */
    model->angleX = 0;
    model->angleY = 0;
    model->angleZ = 0;
    model->scale = 0x100;
    model->scaleZ = 0x100;

    /* the model starts in the middle of the screen */
    model->x = 120 * ONE_PIXEL;
    model->y = 80 * ONE_PIXEL;
    model->z = 0;
    model->lightX = 0;
    model->lightY = 160 * ONE_PIXEL;
    model->lightZ = 160 * ONE_PIXEL;
    model->shadeLit = 16;
    model->shadeDark = -16;

    /* each corner keeps its source point */
    for (j = 0; j < n; j++)
        model->vertices[j].src = verts[j];

    /* each face points at its three corners */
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
void view_model_draw(ViewModel *model, u32 *colourCount)
{
    OamNode *oam;
    s32 i;
    u32 colours;
    s32 matrix;
    s32 attr2;
    ModelFace *face;
    const Vec3 *a;
    s32 pa;
    s32 pb;
    s32 lengths; /* the product of both, squared */
    u32 addG;
    s32 pos[3];

    /* the sprites are written from the list's current place */
    oam = gActiveObjList->oamCur;

    for (i = 0; i < model->vertexCount; i++)
    {
        ModelVertex *vertex = &model->vertices[i];

        /* the corner is copied from the model */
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

        /* the model is scaled, the depth by its own scale */
        vertex->pos.x = vertex->pos.x * model->scale / 256;
        vertex->pos.y = vertex->pos.y * model->scale / 256;
        vertex->pos.z = vertex->pos.z * model->scaleZ / 256;
    }

    /* each face gets a colour of its own, after the ones used so far */
    colours = *colourCount;
    matrix = colours + model->affine;
    attr2 = colours * 16 + model->tile + OAM_PALETTE(model->palette) + OAM_PRIORITY(2);

    /* each face that looks at the viewer becomes a sprite of its own colour */
    for (i = 0; i < model->faceCount; i++)
    {
        face = &model->faces[i];
        a = face->v[0];
        const Vec3 *b = face->v[1];
        const Vec3 *c = face->v[2];
        pos[0] = a->x;

        pos[1] = -a->z;
        pos[2] = a->y;
        s32 bx = b->x;
        s32 by = -b->z;
        s32 cx = c->x;
        s32 cy = -c->z;

        /* the two edges of the face, on the screen */
        s32 abX = bx - pos[0];
        s32 abY = by - pos[1];
        s32 acX = cx - pos[0];
        s32 acY = cy - pos[1];
        s32 area = (acY * abX - abY * acX) / 256;
        if (area <= 0)
            continue; /* seen from behind */

        /* the sprite: a right triangle of 32 pixels that the matrix turns into this one */
        pos[0] = (bx + cx) / (2 * ONE_PIXEL) - 16;
        pos[1] = (by + cy) / (2 * ONE_PIXEL) - 16;
        pos[0] += model->x / ONE_PIXEL;
        pos[1] += model->y / ONE_PIXEL;
        pos[2] = model->z / ONE_PIXEL;
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);

        /* faces off the screen are left out */
        if (pos[0] < -32 || pos[1] < -32 || pos[0] > SCREEN_WIDTH + 32 || pos[1] > SCREEN_HEIGHT + 32)
            continue;

        /* the matrix of the face */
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

        s32 pc = DIV((-abY) << 13, area);
        if (pc > S16_MAX)
            continue;
        if (pc < -S16_MAX)
            continue;

        s32 pd = DIV(abX << 13, area);
        if (pd > S16_MAX)
            continue;
        if (pd < -S16_MAX)
            continue;

        OamAffineParams *affine = &gSys.affine[gSys.oamBank][matrix];
        affine->pa = pa;
        affine->pb = pb;
        affine->pc = pc;
        affine->pd = pd;

        /* its colour (the z of the two edges should be differences, not sums) */
        abX = b->x - a->x;
        acX = c->x - a->x;
        abY = b->y - a->y;
        acY = c->y - a->y;
        s32 abZ = b->z + a->z;
        s32 acZ = c->z + a->z;

        /* the face's normal, as a cross product of its two edges */
        s32 normalX = (abY * acZ - acY * abZ) / (128 * 256);
        s32 normalY = (abZ * acX - acZ * abX) / (128 * 256);
        s32 normalZ = (abX * acY - acX * abY) / (128 * 256);
        s32 lightX = (120 * ONE_PIXEL - model->lightX) / 128;
        s32 lightY = (80 * ONE_PIXEL - model->lightY) / 128;
        s32 lightZ = (-model->lightZ) / 128;

        /* how much the face turns to the light: the dot product, scaled */
        lengths = (normalX * normalX + normalY * normalY + normalZ * normalZ) / 256;
        lengths *= (lightX * lightX + lightY * lightY + lightZ * lightZ) / 256;
        s32 dot = normalX * lightX + normalY * lightY + normalZ * lightZ;
        s32 shade = DIV(dot, gSqrt(lengths));
        shade = (shade + 256) * (model->shadeLit - model->shadeDark) / 512 + model->shadeDark;
        u32 color = face->tile;

        /* the face's colour is darkened or lightened by its shade */
        if (shade != 0)
        {
            u32 addRB;
            s32 factor;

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

        /* the colour is stored in the palette for this face */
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
void view_model_free(ViewModel *model, u32 flags)
{
    heap_free(model->vertices);
    heap_free(model->faces);
    if (flags & 1)
        delete model;
}
