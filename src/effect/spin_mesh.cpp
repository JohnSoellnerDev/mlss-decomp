/* A chain of links, and the lit, spinning meshes. */

#include "global.h"
#include "effect/model_defs.h"
#include "effect/spin_mesh.h"
#include "struct/map_units.h"
#include "struct/obj_list_head.h"
#include "struct/sys.h"
#include "struct/vec.h"
#include "system/heap.h"
#include "system/ram_routines.h"

/* The shading state of the 3D point models (gLightShadeCtx, 0x60 bytes): the light and the OBJ
 * palettes start..end-1 that light_obj_palette_for_shade hands out, with the source palette (0 when free) and
 * the shade each was loaded with. */
struct LightCtx
{
    u8 start;
    u8 end;
    s8 min; /* shade for a face turned away from the light */
    s8 max; /* shade for a face turned toward it */

    s32 x; /* light position */
    s32 y, z;

    const u16 *src[16];
    s8 shade[16];
};

/* What a mesh triangle is drawn with */
struct MeshFaceDef
{
    u32 tile;
    const u16 *palette;
    u8 filler8; /* unknown */
    u8 size : 2;
    u8      : 6;
};

/* A triangle as spin_mesh_build gets it */
struct MeshTri
{
    const Vec3 *v[3];
    MeshFaceDef *def;
};

/* A vertex of a mesh: its position in the source triangles and as drawn */
struct MeshVertex
{
    const Vec3 *src;
    Vec3 pos;
};

/* A triangle of a SpinMesh */
struct MeshFace
{
    u8 half; /* half the sprite's width in pixels */
    u8 size; /* OBJ size */
    u16 tile;
    const u16 *palette;
    Vec3 *v[3];
};

/* A model built by spin_mesh_build, a node of a list: the header, then its vertices, then its faces */
struct SpinMesh
{
    s8 faceCount; /* -1: marked for removal */
    u32 vertexCount : 10;
    u8 shaded       : 1; /* the light shades its faces */
    SpinMesh *next;
    SpinMesh *parent; /* the mesh it moves and turns with */

    s32 x, y, z;
    s32 angleX, angleY, angleZ;
    MeshVertex verts[0];
};

static LightCtx *gLightShadeCtx;

/* Adds v to the list of distinct vertices (n of them so far) unless it is in it already; returns the
   new count. */
static s32 mesh_add_vertex(const Vec3 **verts, const Vec3 *v, s32 n)
{
    s32 i;

    for (i = 0;; i++)
    {
        if (i == n)
        {
            verts[n] = v;
            return n + 1;
        }

        if (verts[i] == v)
            return n;
    }
}

static void spin_mesh_mark_children(SpinMesh *head, SpinMesh *key);
static s32 mesh_face_shade(MeshFace *face);
static s32 light_obj_palette_for_shade(const u16 *pal, s32 shade);

/* ==========================================================================
 * Chain links pulled together
 * ========================================================================== */

/* A link that is too far away from the one before is pulled closer. */
static void chain_pull(ChainLink *prev, ChainLink *cur)
{
    s32 dx;
    s32 dz;

    dx = prev->x - cur->x;
    s32 dy = prev->y - cur->y;
    dz = prev->z - cur->z;

    s32 dist = dx * dx + dy * dy + dz * dz;
    s32 restLen = cur->len;
    if (restLen * restLen < dist)
    {
        dist = gSqrt(dist);
        dist = DIV((dist - restLen) << 12, dist);
        dx = dx * dist / (256 * 256);
        dy = dy * dist / (256 * 256);
        dz = dz * dist / (256 * 256);

        cur->vx += dx;
        cur->vy += dy;
        cur->vz += dz;
        prev->vx -= dx;
        prev->vy -= dy;
        prev->vz -= dz;
    }
}

/* Moves the links by their speed, then pulls neighbors that are too far apart together. */
void chain_links_step(ChainLink *links, s32 count)
{
    s32 i;

    if (links == NULL)
        return;
    if (count <= 0)
        return;

    /* a link that may move goes on by its speed; the others stand still */
    for (i = 0; i < count; i++)
    {
        if (links[i].moves & 1)
        {
            links[i].x += links[i].vx;
            links[i].y += links[i].vy;
            links[i].z += links[i].vz;
        }
        else
        {
            links[i].vx = 0;
            links[i].vz = 0;
            links[i].vy = 0;
        }
    }

    /* each link is pulled together with the one before and the one after */
    for (i = 0; i < count; i++)
    {
        ChainLink *cur = &links[i];

        if (i > 0)
        {
            ChainLink *prev;

            prev = &links[i - 1];
            chain_pull(prev, cur);
        }

        if (i < count - 1)
        {
            ChainLink *next = &links[i + 1];

            chain_pull(next, cur);
        }
    }
}

/* ==========================================================================
 * Spinning meshes: build and draw
 * ========================================================================== */

/* Builds a mesh from triangles and puts it behind `list`. It moves with its parent. */
SpinMesh *spin_mesh_build(SpinMesh *list, SpinMesh *parent, MeshTri *tris, s32 count)
{
    const Vec3 *verts[32];
    s32 vertCount;
    s32 j;
    u32 size;
    SpinMesh *mesh;

    vertCount = 0;

    /* the corners of the triangles are collected, shared ones once */
    for (s32 i = 0; i < count; i++)
    {
        vertCount = mesh_add_vertex(verts, tris[i].v[0], vertCount);
        vertCount = mesh_add_vertex(verts, tris[i].v[1], vertCount);
        vertCount = mesh_add_vertex(verts, tris[i].v[2], vertCount);
    }

    /* room for the corners, the faces and the mesh itself */
    mesh = heap_alloc_block(
        HEAP_EWRAM, vertCount * sizeof(MeshVertex) + (size = count * sizeof(MeshFace) + sizeof(SpinMesh)),
        "OBJ3");
    mesh->faceCount = count;
    mesh->vertexCount = vertCount;
    mesh->parent = parent;

    /* the mesh starts at its parent's place, with no turn */
    mesh->x = 0;
    mesh->y = 0;
    mesh->z = 0;
    mesh->angleX = 0;
    mesh->angleY = 0;
    mesh->angleZ = 0;

    /* the mesh goes into the list, right behind `list` */
    if (list != NULL)
    {
        mesh->next = list->next;
        list->next = mesh;
    }
    else
    {
        mesh->next = NULL;
    }

    /* each corner remembers its source point */
    MeshVertex *vtx = mesh->verts;
    for (j = 0; j < vertCount; j++)
        vtx[j].src = verts[j];

    MeshFace *faces = (MeshFace *)&vtx[vertCount];
    u8 halfWidths[4] = { 7, 15, 31, 63 };

    /* each face gets its size, tile and palette, and its three corners */
    for (j = 0; j < count; j++)
    {
        MeshFaceDef *def = tris[j].def;

        faces[j].half = halfWidths[def->size];
        faces[j].size = def->size;
        faces[j].tile = def->tile;
        faces[j].palette = def->palette;
        faces[j].v[0] = &vtx[model_find_vertex(verts, tris[j].v[0])].pos;
        faces[j].v[1] = &vtx[model_find_vertex(verts, tris[j].v[1])].pos;
        faces[j].v[2] = &vtx[model_find_vertex(verts, tris[j].v[2])].pos;
    }

    return mesh;
}

/* Draws the meshes of a list, seen from the front with perspective: each face that looks at the viewer is
 * an affine sprite with matrix n and up. Meshes that are too near or too far are left out. */
OamNode *spin_mesh_emit_oam(SpinMesh *mesh, OamNode *oam, s32 n)
{
    /* without a light context nothing is drawn */
    if (gLightShadeCtx == NULL)
        return oam;

    for (; mesh != NULL; mesh = mesh->next)
    {
        SpinMesh *ancestor;
        Vec3 pos;

        /* the mesh's place, then each parent's turn and place are added */
        pos.x = mesh->x;
        pos.y = mesh->y;
        pos.z = mesh->z;

        for (ancestor = mesh->parent; ancestor != NULL; ancestor = ancestor->parent)
        {
            s32 *pa = &pos.y;
            s32 *pb = &pos.z;
            u8 a = ancestor->angleX / 256;

            if (a != 0)
            {
                s32 a0 = *pa;

                *pa = (a0 * (gCosineTable[a & 0xFF] / 64) - gSineTable[a & 0xFF] / 64 * *pb) / 256;
                *pb = (*pb * (gCosineTable[a & 0xFF] / 64) + gSineTable[a & 0xFF] / 64 * a0) / 256;
            }

            /* the parent's turn: around x, then y, then z */
            pa = &pos.z;
            pb = &pos.x;

            a = ancestor->angleY / 256;
            if (a != 0)
            {
                s32 a0 = *pa;

                *pa = (a0 * (gCosineTable[a & 0xFF] / 64) - gSineTable[a & 0xFF] / 64 * *pb) / 256;
                *pb = (*pb * (gCosineTable[a & 0xFF] / 64) + gSineTable[a & 0xFF] / 64 * a0) / 256;
            }

            pa = &pos.x;
            pb = &pos.y;

            a = ancestor->angleZ / 256;
            if (a != 0)
            {
                s32 a0 = *pa;

                *pa = (a0 * (gCosineTable[a & 0xFF] / 64) - gSineTable[a & 0xFF] / 64 * *pb) / 256;
                *pb = (*pb * (gCosineTable[a & 0xFF] / 64) + gSineTable[a & 0xFF] / 64 * a0) / 256;
            }

            /* the parent's place is added */
            pos.x += ancestor->x;
            pos.y += ancestor->y;
            pos.z += ancestor->z;
        }

        /* meshes too near or too far are left out */
        if (pos.z < 128 * ONE_PIXEL)
            continue;
        if (pos.z > 4096 * ONE_PIXEL)
            continue;

        MeshVertex *verts = mesh->verts;

        /* every corner is turned by the angles of the mesh and its parents */
        s32 i = mesh->vertexCount;
        while (i-- > 0)
        {
            MeshVertex *v = &verts[i];

            v->pos = *v->src;

            for (ancestor = mesh; ancestor != NULL; ancestor = ancestor->parent)
            {
                s32 *pa = &v->pos.y;
                s32 *pb = &v->pos.z;
                u8 a = ancestor->angleX / 256;

                if (a != 0)
                {
                    s32 a0 = *pa;

                    *pa = (a0 * (gCosineTable[a & 0xFF] / 64) - gSineTable[a & 0xFF] / 64 * *pb) / 256;
                    *pb = (*pb * (gCosineTable[a & 0xFF] / 64) + gSineTable[a & 0xFF] / 64 * a0) / 256;
                }

                pa = &v->pos.z;
                pb = &v->pos.x;

                a = ancestor->angleY / 256;
                if (a != 0)
                {
                    s32 a0 = *pa;

                    *pa = (a0 * (gCosineTable[a & 0xFF] / 64) - gSineTable[a & 0xFF] / 64 * *pb) / 256;
                    *pb = (*pb * (gCosineTable[a & 0xFF] / 64) + gSineTable[a & 0xFF] / 64 * a0) / 256;
                }

                pa = &v->pos.x;
                pb = &v->pos.y;

                a = ancestor->angleZ / 256;
                if (a != 0)
                {
                    s32 a0 = *pa;

                    *pa = (a0 * (gCosineTable[a & 0xFF] / 64) - gSineTable[a & 0xFF] / 64 * *pb) / 256;
                    *pb = (*pb * (gCosineTable[a & 0xFF] / 64) + gSineTable[a & 0xFF] / 64 * a0) / 256;
                }
            }
        }

        /* the faces are looked at from the last to the first */
        s32 count = mesh->faceCount;
        i = count;
        MeshFace *face = (MeshFace *)&verts[mesh->vertexCount] + count;

        while (i-- > 0)
        {
            Vec3 *a;
            s32 pal;

            face--;
            a = face->v[0];
            Vec3 *b = face->v[1];
            Vec3 *c = face->v[2];

            /* the corners of the face, in space */
            s32 x = a->x;
            s32 y = a->y;
            s32 bx = b->x;
            s32 by = b->y;
            s32 cx = c->x;
            s32 cy = c->y;

            /* the two edges from the first corner, halved */
            s32 abX = (bx - x) / 2;
            s32 abY = (by - y) / 2;
            s32 acX = (cx - x) / 2;
            s32 acY = (cy - y) / 2;
            s32 area = (acY * abX - abY * acX) / 256 * 32;
            if (area <= 0)
                continue; /* seen from behind */

            /* the sprite: a right triangle that the matrix turns into this one */
            x = (bx + cx) / 2 - face->half * ONE_PIXEL;
            y = (by + cy) / 2 - face->half * ONE_PIXEL;
            x = DIV((x + pos.x - 120 * ONE_PIXEL) * 256, pos.z) + 120;
            y = DIV((y + pos.y - 80 * ONE_PIXEL) * 256, pos.z) + 80;

            /* faces that are off the screen are left out */
            if (x < -32 || y < -32 || x > SCREEN_WIDTH + 32 || y > SCREEN_HEIGHT + 32)
                continue;

            /* the size of the sprite, by its distance */
            s32 sizeInDepth = face->half * pos.z / 16;
            s32 pa = DIV(sizeInDepth * acY, area);
            if (pa > S16_MAX)
                continue;
            if (pa < -S16_MAX)
                continue;

            s32 pb = DIV(sizeInDepth * -acX, area);
            if (pb > S16_MAX)
                continue;
            if (pb < -S16_MAX)
                continue;

            s32 pc = DIV(sizeInDepth * -abY, area);
            if (pc > S16_MAX)
                continue;
            if (pc < -S16_MAX)
                continue;

            s32 pd = DIV(abX * sizeInDepth, area);
            if (pd > S16_MAX)
                continue;
            if (pd < -S16_MAX)
                continue;

            /* the matrix for the face goes into the affine slot n */
            OamAffineParams *affine = &gSys.affine[gSys.oamBank][n];
            affine->pa = pa;
            affine->pb = pb;
            affine->pc = pc;
            affine->pd = pd;

            /* a shaded mesh takes a palette for the face's shade; else a plain one */
            if (mesh->shaded)
                pal = light_obj_palette_for_shade(face->palette, mesh_face_shade(face));
            else
                pal = light_obj_palette_for_shade(face->palette, 0);

            /* the sprite is written into the list */
            oam->attr0 = OAM_Y(y) | OAM_AFFINE_DOUBLE;
            oam->attr1 = OAM_X(x) | OAM_SIZE(face->size) | OAM_MATRIX(n);
            n++;
            oam->attr2 = OAM_PALETTE(pal) | face->tile;
            oam->key = (pos.z + (a->z + b->z + c->z) / 2) >> 8;
            oam->attr3 = 0;
            oam = oam->next;
        }
    }

    return oam;
}

/* ==========================================================================
 * Light: shades and the palettes for them
 * ========================================================================== */

/* The light and its palettes, made on first use. */
LightCtx *light_ctx_get_or_alloc(void)
{
    if (gLightShadeCtx == NULL)
    {
        gLightShadeCtx = heap_alloc_block(HEAP_EWRAM, sizeof(LightCtx), "Ob3L");
        gMemFill(0, gLightShadeCtx, sizeof(LightCtx));
        gLightShadeCtx->min = -16;
        gLightShadeCtx->max = 16;
        gLightShadeCtx->start = 0;
        gLightShadeCtx->end = 16;
    }

    return gLightShadeCtx;
}

/* Shade of a face: from min when it is turned away from the light to max when it looks at it. */
static s32 mesh_face_shade(MeshFace *face)
{
    Vec3 *a = face->v[0];
    Vec3 *b = face->v[1];
    Vec3 *c = face->v[2];
    s32 abX = (b->x - a->x) / 128;
    s32 abY = (b->y - a->y) / 128;
    s32 abZ = (b->z - a->z) / 128;
    s32 acX = (c->x - a->x) / 128;
    s32 acY = (c->y - a->y) / 128;
    s32 acZ = (c->z - a->z) / 128;
    s32 normalX = (abY * acZ - acY * abZ) / 2;
    s32 normalY = (abZ * acX - abX * acZ) / 2;
    s32 normalZ = (abX * acY - acX * abY) / 2;
    s32 lightX = (120 * ONE_PIXEL - gLightShadeCtx->x) / 128;
    s32 lightY = (80 * ONE_PIXEL - gLightShadeCtx->y) / 128;
    s32 lightZ = -gLightShadeCtx->z / 128;
    s32 lengths; /* the product of both */
    s32 dark;
    s32 cosine;
    s32 dot;
    s32 lit;

    lengths = (normalX * normalX + normalY * normalY + normalZ * normalZ) / 256;
    lengths *= (lightX * lightX + lightY * lightY + lightZ * lightZ) / 256;
    lengths = gSqrt(lengths);
    dot = normalX * lightX + normalY * lightY + normalZ * lightZ;
    cosine = DIV(dot, lengths);
    dark = gLightShadeCtx->min;
    lit = gLightShadeCtx->max;
    return (cosine + 256) * (lit - dark) / 512 + dark;
}

/* An OBJ palette with the colors of pal at a shade below 0 (darker) or above (lighter): one that has
 * them already, or a free one. Returns -1 when all are taken. */
static s32 light_obj_palette_for_shade(const u16 *pal, s32 shade)
{
    s32 slot = -1;
    s32 i;
    u16 *dst;

    /* the palettes are searched from the last slot down */
    i = gLightShadeCtx->end;
    while (i-- != gLightShadeCtx->start)
    {
        if (gLightShadeCtx->src[i] == NULL)
            slot = i;
        else if (gLightShadeCtx->src[i] == pal && gLightShadeCtx->shade[i] == shade)
            return i;
    }

    /* all palettes are taken; the caller gets -1 */
    if (slot < 0)
        return -1;

    /* the free palette is filled with the shade */
    dst = OBJ_PALETTE(slot);
    gLightShadeCtx->src[slot] = pal;
    gLightShadeCtx->shade[slot] = shade;
    gSys.objPalDirty |= 1 << slot;

    /* no shade: the colors are copied */
    if (shade == 0)
    {
        MEM_COPY(pal, dst, PALETTE_SIZE);
    }
    else
    {
        u32 addG;
        u32 addRB;
        u32 factor;

        /* Mixes the color with black or white: the shade goes from -32 (black) to 32 (white). */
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

        /* each of the 16 colors is mixed */
        for (s32 n = 0; n < 16; n++)
        {
            u32 color = pal[n];
            u32 redBlue = color & RGB_RED_AND_BLUE;
            u32 green = color & RGB_GREEN;

            dst[n] = (((redBlue * factor + addRB) >> 5) & RGB_RED_AND_BLUE) |
                     (((green * factor + addG) >> 5) & RGB_GREEN);
        }
    }

    return slot;
}

/* ==========================================================================
 * Removing meshes and their children
 * ========================================================================== */

/* Marks a mesh and those that move with it for removal. */
static void spin_mesh_mark_children(SpinMesh *head, SpinMesh *key)
{
    SpinMesh *node;

    for (node = head; node != NULL; node = node->next)
    {
        if (key == node->parent)
            spin_mesh_mark_children(head, node);
        else if (key == node)
            node->faceCount = -1;
    }
}

/* Removes a mesh and those that move with it from the list; key NULL frees the whole list. Returns the
 * new head. */
SpinMesh *spin_mesh_remove(SpinMesh *head, SpinMesh *key)
{
    SpinMesh *node;
    SpinMesh *next;
    SpinMesh *prev;

    if (key == NULL)
    {
        SpinMesh *all = head;

        while (all != NULL)
        {
            next = all->next;
            heap_free(all);
            all = next;
        }

        return NULL;
    }

    /* the meshes that move with the key are marked for removal */
    spin_mesh_mark_children(head, key);
    prev = NULL;

    for (node = head; node != NULL; node = next)
    {
        next = node->next;

        /* a marked mesh has a negative face count */
        if (node->faceCount < 0)
        {
            if (prev != NULL)
                prev->next = next;
            else
                head = next;

            /* the mesh's memory is given back */
            heap_free(node);
        }
    }

    return head;
}

void light_ctx_clear_pal_slots(void)
{
    gMemFill(0, gLightShadeCtx->src, sizeof gLightShadeCtx->src);
}

void light_ctx_free(void)
{
    heap_free(gLightShadeCtx);
    gLightShadeCtx = NULL;
}
