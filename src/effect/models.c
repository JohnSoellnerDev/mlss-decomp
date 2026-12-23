/* agbcc: -fno-builtin */
/* Models of triangles drawn as affine sprites, and a grid of cells. */

#include "global.h"
#include "battle/battle_engine.h"
#include "effect/model_defs.h"
#include "effect/models.h"
#include "struct/obj_list_head.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vec.h"
#include "system/heap.h"
#include "system/ram_routines.h"
#include "system/task.h"

/* The task that closes the screen with a grid of turning squares (cell_grid_step) */
struct CellGrid
{
    struct Task task;
    u32 *flag; /* cleared when it is over */
    u16 frame;
    u16 tile;
    u32 palette : 4;
    u8 cols : 4;
    u32 rows : 4;
    u8 unk25_4 : 4;
    s16 speed; /* of the turn */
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
    s8 shadeLit; /* shade of a face turned toward the light */
    s8 shadeDark; /* and of one turned away */
};

extern const u8 gCellVtable[];
extern const u8 gTagObj3A[];
extern const u8 gTagObj3B[];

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
    model->scale = 0x100;
    model->scaleZ = 0x100;
    model->x = 0x7800;
    model->y = 0x5000;
    model->z = 0;
    model->lightX = 0;
    model->lightY = 0xA000;
    model->lightZ = 0xA000;
    model->shadeLit = 0x10;
    model->shadeDark = -0x10;
    for (j = 0; j < n; j++)
        model->vertices[j].src = verts[j];
    for (j = 0; j < count; j++)
    {
        model->faces[j].v[0] = &model->vertices[model_find_vertex(verts, tris[j].v[0])].pos;
        model->faces[j].v[1] = &model->vertices[model_find_vertex(verts, tris[j].v[1])].pos;
        model->faces[j].v[2] = &model->vertices[model_find_vertex(verts, tris[j].v[2])].pos;
        model->faces[j].tile = tris->tile;
    }
    return model;
}

/* Draws the faces that look at the viewer, each as an affine sprite of a triangle in its own colour,
 * shaded by the light. *slotCounter counts the colours and matrices used so far. */
void view_model_draw(struct ViewModel *model, u32 *slotCounter)
{
    struct OamNode *oam;
    s32 i;
    struct ModelVertex *entry;
    u32 slot;
    s32 affIndex;
    s32 tileAttr;
    struct ModelFace *face;
    const struct Vec3 *v0;
    const struct Vec3 *v1;
    const struct Vec3 *v2;
    s32 v1x;
    s32 v1y;
    s32 v2x;
    s32 v2y;
    s32 e1x;
    s32 e1y;
    s32 e2x;
    s32 e2y;
    s32 det;
    s32 invA;
    s32 invB;
    s32 invC;
    s32 invD;
    s32 z1;
    s32 z2;
    s32 nx;
    s32 ny;
    s32 nz;
    s32 lx;
    s32 ly;
    s32 lz;
    s32 len;
    s32 dot;
    s32 light;
    u32 color;
    u32 rb;
    s32 f;
    u32 addRB;
    u32 addG;
    u16 *paletteBuf;
    s32 pos[3];
    struct OamAffineParams *affine;

    paletteBuf = OBJ_PALETTE(0);
    oam = gModelCtx->oamCur;
    for (i = 0; i < model->vertexCount; i++)
    {
        entry = &model->vertices[i];
        entry->pos.x = entry->src->x;
        entry->pos.y = entry->src->y;
        entry->pos.z = entry->src->z;
        spin_rotate(&entry->pos.y, &entry->pos.z, model->angleX);
        spin_rotate(&entry->pos.z, &entry->pos.x, model->angleY);
        spin_rotate(&entry->pos.x, &entry->pos.y, model->angleZ);
        entry->pos.x = entry->pos.x * model->scale / 0x100;
        entry->pos.y = entry->pos.y * model->scale / 0x100;
        entry->pos.z = entry->pos.z * model->scaleZ / 0x100;
    }

    slot = *slotCounter;
    affIndex = slot + model->affine;
    tileAttr = slot * 16 + model->tile + (model->palette << 12) + 0x800;
    for (i = 0; i < model->faceCount; i++)
    {
        face = &model->faces[i];
        v0 = face->v[0];
        v1 = face->v[1];
        v2 = face->v[2];
        pos[0] = v0->x;
        pos[1] = -v0->z;
        pos[2] = v0->y;
        v1x = v1->x;
        v1y = -v1->z;
        v2x = v2->x;
        v2y = -v2->z;
        e1x = v1x - pos[0];
        e1y = v1y - pos[1];
        e2x = v2x - pos[0];
        e2y = v2y - pos[1];
        det = (e2y * e1x - e1y * e2x) / 0x100;
        if (det <= 0)
            continue;
        pos[0] = (v1x + v2x) / 0x200 - 0x10;
        pos[1] = (v1y + v2y) / 0x200 - 0x10;
        pos[0] += model->x / 0x100;
        pos[1] += model->y / 0x100;
        pos[2] = model->z / 0x100;
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);
        if (pos[0] < -0x20 || pos[1] < -0x20 || pos[0] > 0x110 || pos[1] > 0xC0)
            continue;
        invA = DIV(e2y << 13, det);
        if (invA > 0x7FFF)
            continue;
        if (invA < -0x7FFF)
            continue;
        invB = DIV((-e2x) << 13, det);
        if (invB > 0x7FFF)
            continue;
        if (invB < -0x7FFF)
            continue;
        invC = DIV((-e1y) << 13, det);
        if (invC > 0x7FFF)
            continue;
        if (invC < -0x7FFF)
            continue;
        invD = DIV(e1x << 13, det);
        if (invD > 0x7FFF)
            continue;
        if (invD < -0x7FFF)
            continue;
        affine = OAM_AFFINE(affIndex);

        affine->pa = invA;
        affine->pb = invB;
        affine->pc = invC;
        affine->pd = invD;

        e1x = v1->x - v0->x;
        e2x = v2->x - v0->x;
        e1y = v1->y - v0->y;
        e2y = v2->y - v0->y;
        z1 = v1->z + v0->z;
        z2 = v2->z + v0->z;
        nx = (e1y * z2 - e2y * z1) / 0x8000;
        ny = (z1 * e2x - z2 * e1x) / 0x8000;
        nz = (e1x * e2y - e2x * e1y) / 0x8000;
        lx = (0x7800 - model->lightX) / 0x80;
        ly = (0x5000 - model->lightY) / 0x80;
        lz = (-model->lightZ) / 0x80;
        len = (nx * nx + ny * ny + nz * nz) / 0x100;
        len *= (lx * lx + ly * ly + lz * lz) / 0x100;
        dot = nx * lx + ny * ly + nz * lz;
        light = DIV(dot, SQRT(len));
        light = ((light + 0x100) * (model->shadeLit - model->shadeDark)) / 0x200 + model->shadeDark;
        color = face->tile;
        if (light != 0)
        {
            if (light < 0)
            {
                f = light + 0x20;
                addRB = 0;
                addG = 0;
            }
            else
            {
                f = 0x20 - light;
                addRB = (light << 5) | (light << 15);
                addG = light << 10;
            }
            rb = color & 0x7C1F;
            color &= 0x3E0;
            color = (((rb * f + addRB) >> 5) & 0x7C1F) | (((color * f + addG) >> 5) & 0x3E0);
        }
        paletteBuf[model->palette * 16 + ++slot] = color;
        oam->attr0 = (pos[1] & 0xFF) | 0x100;
        oam->attr1 = (pos[0] & 0x1FF) | 0x8000 | (affIndex << 9);
        affIndex++;
        oam->attr2 = tileAttr;
        tileAttr += 0x10;
        oam->key = (pos[2] << 14) | 0x80000000;
        oam->attr3 = 0;
        oam = oam->next;
    }
    *slotCounter = slot;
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
    model->scale = 0x100;
    model->scaleZ = 0x100;
    model->x = 0x7800;
    model->y = 0x5000;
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
    u32 base;
    s32 rotIndex;
    s32 attr2;
    struct ModelFace *face;
    s32 a1;
    s32 b1;
    s32 a2;
    s32 b2;
    s32 det;
    struct ModelVertex *vertex;
    const struct Vec3 *p0;
    const struct Vec3 *p1;
    const struct Vec3 *p2;
    s32 x1;
    s32 y1;
    s32 x2;
    s32 y2;
    s32 pa;
    s32 pb;
    s32 pc;
    s32 pd;
    vu16 *cell;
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
        vertex->pos.x = vertex->pos.x * model->scale / 0x100;
        vertex->pos.y = vertex->pos.y * model->scale / 0x100;
        vertex->pos.z = vertex->pos.z * model->scaleZ / 0x100;
    }

    base = *matrixCount;
    rotIndex = base + model->affine;
    attr2 = (model->palette << 12) + 0x800;
    for (i = 0; i < model->faceCount; i++)
    {
        face = &model->faces[i];
        p0 = face->v[0];
        p1 = face->v[1];
        p2 = face->v[2];
        pos[0] = p0->x;
        pos[1] = -p0->y;
        pos[2] = p0->z;
        x1 = p1->x;
        y1 = -p1->y;
        x2 = p2->x;
        y2 = -p2->y;
        a1 = (((x1 - pos[0]) * 31) << 3) / 0x100;
        b1 = (((y1 - pos[1]) * 31) << 3) / 0x100;
        a2 = (((x2 - pos[0]) * 31) << 3) / 0x100;
        b2 = (((y2 - pos[1]) * 31) << 3) / 0x100;
        det = (b2 * a1 - b1 * a2) / 0x100;
        if (det <= 0)
            continue;
        pos[0] = ((x1 + x2 + 0x100) / 0x200) - 0x10;
        pos[1] = ((y1 + y2 + 0x100) / 0x200) - 0x10;
        pos[0] += (model->x + 0x80) / 0x100;
        pos[1] += (model->y + 0x80) / 0x100;
        pos[2] = (model->z + 0x80) / 0x100;
        world_to_screen(&pos[0], &pos[1], &pos[2], 0);
        if (pos[0] < -0x10 || pos[1] < -0x10 || pos[0] > 0x100 || pos[1] > 0xB0)
            continue;
        pa = DIV(b2 << 12, det);
        if (pa > 0x7FFF)
            continue;
        if (pa < -0x7FFF)
            continue;
        pb = DIV((-a2) << 12, det);
        if (pb > 0x7FFF)
            continue;
        if (pb < -0x7FFF)
            continue;
        pc = DIV((-b1) << 12, det);
        if (pc > 0x7FFF)
            continue;
        if (pc < -0x7FFF)
            continue;
        pd = DIV(a1 << 12, det);
        if (pd > 0x7FFF)
            continue;
        if (pd < -0x7FFF)
            continue;
        cell = (vu16 *)OAM_AFFINE(rotIndex);
        cell[3];
        cell[3] = pa;
        cell[7];
        cell[7] = pb;
        cell[11];
        cell[11] = pc;
        cell[15];
        cell[15] = pd;
        oam->attr0 = (pos[1] & 0xFF) | 0x300;
        oam->attr1 = (pos[0] & 0x1FF) | 0x4000;
        oam->attr1 |= rotIndex << 9;
        rotIndex++;
        oam->attr2 = attr2 | face->tile;
        oam->key = (pos[2] << 14) | 0x80000000;
        oam->attr3 = 0;
        oam = oam->next;
    }
    *matrixCount = base;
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
    s32 cellW = (cols + 0xEF) / cols;
    s32 cellH = (rows + 0x9F) / rows;
    s32 visible = 0;
    s32 k;

    if (speed != 0)
        obj->frame = frame + 1;
    for (k = 0x21 - (cols + rows); k <= 0x1F; k++)
    {
        s32 angle = frame * speed + k * stagger - stagger * 0x20;

        if (angle <= 0)
        {
            struct OamAffineParams *affine = OAM_AFFINE(k);

            affine->pa = DIV(0x2000, cellW);
            affine->pb = 0;
            affine->pc = 0;
            affine->pd = DIV(0x2000, cellH);
            visible |= 1 << k;
        }
        else if (angle <= 0x3F)
        {
            struct OamAffineParams *affine;
            s32 t = gCosineTable[angle & 0xFF] / 0x40;
            s32 a = cellW * (t + 0x100) / 2;
            s32 c = (t - 0x100) * cellH / 2;
            s32 b = cellW * (t - 0x100) / 2;
            s32 d = (t + 0x100) * cellH / 2;

            t = (a * d - c * b) / 0x100; /* the determinant */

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
        u32 attr2 = (palette << 12) | tile;
        s32 row;
        s32 col;
        s32 x;
        s32 y;

        for (row = 0, y = (cellH - 0x20) / 2; row < rows; row++, y += cellH)
        {
            y &= 0xFF;
            for (col = 0, x = (cellW - 0x20) / 2; col < cols; col++, x += cellW)
            {
                s32 diagonal = 0x1F - (row + col);

                if ((1 << diagonal) & visible)
                {
                    x &= 0x1FF;
                    oam[0] = y | 0x100;
                    oam[1] = x | 0x8000 | (diagonal << 9);
                    oam[2] = attr2;
                    oam += 4;
                }
            }
        }
        gSys.oamCur = oam;
    }
}

void cell_grid_destroy(struct CellGrid *obj, u32 kind)
{
    obj->task.vtable = gCellVtable;
    if (obj->flag != NULL)
        *obj->flag = 0;
    task_remove(&obj->task, kind);
}

/* Constructor: a screen of 12 x 5 squares made of the tile. */
struct CellGrid *cell_grid_init(struct CellGrid *obj, u32 kind, const u8 *tag, u32 tile, u32 palette)
{
    task_insert(&obj->task, kind, tag);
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
