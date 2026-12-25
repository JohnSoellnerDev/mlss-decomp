/* Models of triangles drawn as affine sprites, and a grid of cells. */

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

/* The task that uncovers the screen: squares cover it and turn away, one diagonal after the other
 * (cell_grid_step). */
struct CellGrid
{
    struct Task task;
    u32 *flag; /* cleared when it is over */
    u16 frame;
    u16 tile;

    u32 palette : 4;
    u8 cols     : 4;
    u32 rows    : 4;
    u8 unk25_4  : 4; /* only cleared */

    s16 speed;   /* of the turn */
    s16 stagger; /* by how much a diagonal lags behind the one before */
};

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

#define MODEL_SCALE(pos, model)               \
    (pos).x = (pos).x * (model)->scale / 256; \
    (pos).y = (pos).y * (model)->scale / 256; \
    (pos).z = (pos).z * (model)->scaleZ / 256

/* Where the sprite of a face is drawn: by the height of the model (y), over all that is not a model */
#define MODEL_DRAW_KEY(depth) (((depth) << 14) | OAM_KEY_PRIORITY(2))

extern const u8 gCellVtable[];
extern const u8 gTagObj3A[];
extern const u8 gTagObj3B[];

/* ==========================================================================
 * Models made of triangles
 * ========================================================================== */

/* Adds v to the list of distinct vertices (*count of them so far) unless it is in it already. */
static inline void model_add_vertex(const struct Vec3 **verts, const struct Vec3 *v, s32 *count)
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

    model->vertices = heap_alloc_block(1, n << 4, gTagObj3A);
    model->faces = heap_alloc_block(1, count << 4, gTagObj3A);
    model->faceCount = count;
    model->vertexCount = n;
    model->tile = tile;
    model->palette = palette;
    model->affine = affine;

    model->angleX = 0;
    model->angleY = 0;
    model->angleZ = 0;
    model->scale = FIXED(1);
    model->scaleZ = FIXED(1);

    model->x = PIXELS(120);
    model->y = PIXELS(80);
    model->z = 0;

    model->lightX = 0;
    model->lightY = PIXELS(160);
    model->lightZ = PIXELS(160);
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
    u16 *palettes;
    s32 pos[3];

    palettes = OBJ_PALETTE(0);
    oam = gModelCtx->oamCur;

    for (i = 0; i < model->vertexCount; i++)
    {
        vertex = &model->vertices[i];
        vertex->pos.x = vertex->src->x;
        vertex->pos.y = vertex->src->y;
        vertex->pos.z = vertex->src->z;
        ROTATE_XYZ(vertex->pos, model);
        MODEL_SCALE(vertex->pos, model);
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
        pos[0] = (bx + cx) / PIXELS(2) - 16;
        pos[1] = (by + cy) / PIXELS(2) - 16;
        pos[0] += TO_PIXELS(model->x);
        pos[1] += TO_PIXELS(model->y);
        pos[2] = TO_PIXELS(model->z);
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);
        if (pos[0] < -32 || pos[1] < -32 || pos[0] > SCREEN_WIDTH + 32 || pos[1] > SCREEN_HEIGHT + 32)
            continue;

        AFFINE_PARAM(pa, acY << 13, area);
        AFFINE_PARAM(pb, (-acX) << 13, area);
        AFFINE_PARAM(pc, (-abY) << 13, area);
        AFFINE_PARAM(pd, abX << 13, area);
        SET_AFFINE(matrix, pa, pb, pc, pd);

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
        lightX = (PIXELS(120) - model->lightX) / 128;
        lightY = (PIXELS(80) - model->lightY) / 128;
        lightZ = (-model->lightZ) / 128;

        lengths = DOT(normal, normal) / 256;
        lengths *= DOT(light, light) / 256;
        dot = DOT(normal, light);
        shade = DIV(dot, SQRT(lengths));
        shade = SHADE_BY_LIGHT(shade, model->shadeDark, model->shadeLit);
        color = face->tile;

        if (shade != 0)
        {
            SHADE_SETUP(shade, factor, addRB, addG)
            color = shade_color(color, factor, addRB, addG);
        }

        palettes[model->palette * 16 + ++colours] = color;

        oam->attr0 = OAM_Y(pos[1]) | OAM_AFFINE_ON;
        oam->attr1 = OAM_X(pos[0]) | OAM_SIZE(2) | OAM_MATRIX(matrix);
        matrix++;
        oam->attr2 = attr2;
        attr2 += 16;
        oam->key = MODEL_DRAW_KEY(pos[2]);
        oam->attr3 = 0;
        oam = oam->next;
    }

    *colourCount = colours;
    gSys.objPalDirty |= 1 << model->palette;
    gModelCtx->oamCur = oam;
}

/* flags bit 0: frees the model itself too. */
void view_model_free(struct ViewModel *model, u32 flags)
{
    heap_free(model->vertices);
    heap_free(model->faces);
    if (flags & 1)
        heap_delete(model);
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

    model->vertices = heap_alloc_block(1, vertCount << 4, gTagObj3B);
    model->faces = heap_alloc_block(1, count << 4, gTagObj3B);
    model->faceCount = count;
    model->vertexCount = vertCount;
    model->palette = palette;
    model->affine = affine;

    model->angleX = 0;
    model->angleY = 0;
    model->angleZ = 0;
    model->scale = FIXED(1);
    model->scaleZ = FIXED(1);

    model->x = PIXELS(120);
    model->y = PIXELS(80);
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

    oam = gModelCtx->oamCur;

    for (i = 0; i < model->vertexCount; i++)
    {
        vertex = &model->vertices[i];
        vertex->pos.x = vertex->src->x;
        vertex->pos.y = vertex->src->y;
        vertex->pos.z = vertex->src->z;
        spin_rotate(&vertex->pos.z, &vertex->pos.x, model->angleY);
        spin_rotate(&vertex->pos.y, &vertex->pos.z, model->angleX);
        spin_rotate(&vertex->pos.x, &vertex->pos.y, model->angleZ);
        MODEL_SCALE(vertex->pos, model);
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
        pos[0] = ((bx + cx + PIXELS(1)) / PIXELS(2)) - 16;
        pos[1] = ((by + cy + PIXELS(1)) / PIXELS(2)) - 16;
        pos[0] += TO_PIXELS(model->x + FIXED(0.5));
        pos[1] += TO_PIXELS(model->y + FIXED(0.5));
        pos[2] = TO_PIXELS(model->z + FIXED(0.5));
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);
        if (pos[0] < -16 || pos[1] < -16 || pos[0] > SCREEN_WIDTH + 16 || pos[1] > SCREEN_HEIGHT + 16)
            continue;

        AFFINE_PARAM(pa, acY << 12, area);
        AFFINE_PARAM(pb, (-acX) << 12, area);
        AFFINE_PARAM(pc, (-abY) << 12, area);
        AFFINE_PARAM(pd, abX << 12, area);
        SET_AFFINE(matrix, pa, pb, pc, pd);

        oam->attr0 = OAM_Y(pos[1]) | OAM_AFFINE_DOUBLE;
        oam->attr1 = OAM_X(pos[0]) | OAM_SIZE(1) | OAM_MATRIX(matrix);
        matrix++;
        oam->attr2 = attr2 | face->tile;
        oam->key = MODEL_DRAW_KEY(pos[2]);
        oam->attr3 = 0;
        oam = oam->next;
    }

    *matrixCount = count; /* the same as before: the matrices used aren't counted */
    gSys.objPalDirty |= 1 << model->palette;
    gModelCtx->oamCur = oam;
}

/* flags bit 0: frees the model itself too. */
void spin_model_free(struct SpinModel *model, u32 flags)
{
    heap_free(model->vertices);
    heap_free(model->faces);
    if (flags & 1)
        heap_delete(model);
}

/* ==========================================================================
 * The grid of cells
 * ========================================================================== */

/* Turns the squares of the grid one diagonal after the other. The squares of a diagonal share a matrix. */
void cell_grid_step(struct CellGrid *obj)
{
    s32 frame = obj->frame;
    s32 tile = obj->tile;
    u32 palette = obj->palette;
    s32 cols = obj->cols;
    s32 rows = obj->rows;
    s32 speed = obj->speed;
    s32 stagger = obj->stagger;
    s32 cellW = (cols + SCREEN_WIDTH - 1) / cols;
    s32 cellH = (rows + SCREEN_HEIGHT - 1) / rows;
    s32 visible = 0; /* a bit per matrix */
    s32 k;           /* the matrix */

    if (speed != 0)
        obj->frame = frame + 1;

    for (k = 33 - (cols + rows); k < 32; k++)
    {
        s32 angle = frame * speed + k * stagger - stagger * 32;

        if (angle <= 0)
        {
            struct OamAffineParams *affine = OAM_AFFINE(k);

            affine->pa = DIV(FIXED(32), cellW);
            affine->pb = 0;
            affine->pc = 0;
            affine->pd = DIV(FIXED(32), cellH);
            visible |= 1 << k;
        }
        else if (angle < 64)
        {
            struct OamAffineParams *affine;
            s32 t = COSINE(angle);
            s32 a = cellW * (t + FIXED(1)) / 2;
            s32 c = (t - FIXED(1)) * cellH / 2;
            s32 b = cellW * (t - FIXED(1)) / 2;
            s32 d = (t + FIXED(1)) * cellH / 2;

            t = (a * d - c * b) / 256; /* the determinant */

            d = DIV((d * 31) << 8, t);
            b = DIV((b * -31) << 8, t);
            c = DIV((c * -31) << 8, t);
            a = DIV((a * 31) << 8, t);

            affine = OAM_AFFINE(k);
            affine->pa = d;
            affine->pb = b;
            affine->pc = c;
            affine->pd = a;
            visible |= 1 << k;
        }
    }

    if (visible == 0)
    {
        if (obj != NULL)
        {
            obj->task.vtable = gCellVtable;
            if (obj->flag != NULL)
                *obj->flag = 0;
            task_remove(&obj->task, 3);
        }
    }
    else
    {
        u16 *oam = gSys.oamCur;
        u32 attr2 = OAM_PALETTE(palette) | tile;
        s32 row;
        s32 col;
        s32 x;
        s32 y;

        for (row = 0, y = (cellH - 32) / 2; row < rows; row++, y += cellH)
        {
            y = OAM_Y(y);
            for (col = 0, x = (cellW - 32) / 2; col < cols; col++, x += cellW)
            {
                s32 diagonal = 31 - (row + col);

                if ((1 << diagonal) & visible)
                {
                    x = OAM_X(x);
                    oam[0] = y | OAM_AFFINE_ON;
                    oam[1] = x | OAM_SIZE(2) | OAM_MATRIX(diagonal);
                    oam[2] = attr2;
                    oam += 4;
                }
            }
        }

        gSys.oamCur = oam;
    }
}

void cell_grid_destroy(struct CellGrid *obj, u32 flags)
{
    obj->task.vtable = gCellVtable;
    if (obj->flag != NULL)
        *obj->flag = 0;
    task_remove(&obj->task, flags);
}

/* Constructor: a screen of 12 x 5 squares made of the tile. */
struct CellGrid *cell_grid_init(struct CellGrid *obj, u32 prio, const u8 *tag, u32 tile, u32 palette)
{
    task_insert(&obj->task, prio, tag);
    obj->task.vtable = gCellVtable;
    obj->frame = 0;
    obj->flag = NULL;

    obj->tile = tile;
    obj->palette = palette;
    obj->cols = 12;
    obj->rows = 5;
    obj->unk25_4 = 0;

    obj->speed = 3;
    obj->stagger = 6;

    return obj;
}
