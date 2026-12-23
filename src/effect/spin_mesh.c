/* agbcc: -fno-builtin */
/* A chain of links, and the lit, spinning meshes. */

#include <string.h>
#include "global.h"
#include "effect/model_defs.h"
#include "effect/spin_mesh.h"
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
    s32 y;
    s32 z;
    const u16 *src[16];
    s8 shade[16];
};

/* What a mesh triangle is drawn with */
struct MeshFaceDef
{
    u32 tile;
    const u16 *palette;
    u8 unk8;
    u8 size : 2;
    u8 unk9_2 : 6;
};

/* A triangle as spin_mesh_build gets it */
struct MeshTri
{
    const struct Vec3 *v[3];
    struct MeshFaceDef *def;
};

/* A vertex of a mesh: its position in the source triangles and as drawn */
struct MeshVertex
{
    const struct Vec3 *src;
    struct Vec3 pos;
};

/* A triangle of a SpinMesh */
struct MeshFace
{
    u8 half; /* half the sprite's width in pixels (gLowBitMasks4) */
    u8 size; /* OBJ size */
    u16 tile;
    const u16 *palette;
    struct Vec3 *v[3];
};

/* A model built by spin_mesh_build, a node of a list: the header, then its vertices, then its faces */
struct SpinMesh
{
    s8 faceCount; /* -1: marked for removal */
    u32 vertexCount : 10;
    u8 shaded : 1; /* the light shades its faces */
    struct SpinMesh *next;
    struct SpinMesh *parent; /* the mesh it moves and turns with */
    s32 x;
    s32 y;
    s32 z;
    s32 angleX;
    s32 angleY;
    s32 angleZ;
    struct MeshVertex verts[0];
};

extern struct LightCtx *gLightShadeCtx;
extern const u8 gTagObj3C[];
extern const u8 gLowBitMasks4[];
extern const u8 gTagOb3l[];

/* Adds v to the list of distinct vertices (n of them so far) unless it is in it already; returns the
   new count. */
static inline s32 mesh_add_vertex(const struct Vec3 **verts, const struct Vec3 *v, s32 n)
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

/* Moves the links by their speed, then pulls neighbours that are too far apart together. */
void chain_links_step(struct ChainLink *links, s32 count)
{
    s32 i;
    s32 dx;
    s32 dy;
    s32 dz;
    s32 dist;
    s32 restLen;
    struct ChainLink *cur;
    struct ChainLink *prev;
    struct ChainLink *next;

    if (links == NULL)
        return;
    if (count <= 0)
        return;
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
    for (i = 0; i < count; i++)
    {
        cur = &links[i];
        if (i > 0)
        {
            prev = &links[i - 1];
            dx = prev->x - cur->x;
            dy = prev->y - cur->y;
            dz = prev->z - cur->z;
            dist = dx * dx + dy * dy + dz * dz;
            restLen = cur->len;
            if (restLen * restLen < dist)
            {
                dist = SQRT(dist);
                dist = DIV((dist - restLen) << 12, dist);
                dx = dx * dist / 0x10000;
                dy = dy * dist / 0x10000;
                dz = dz * dist / 0x10000;
                cur->vx += dx;
                cur->vy += dy;
                cur->vz += dz;
                prev->vx -= dx;
                prev->vy -= dy;
                prev->vz -= dz;
            }
        }
        if (i < count - 1)
        {
            next = &links[i + 1];
            dx = next->x - cur->x;
            dy = next->y - cur->y;
            dz = next->z - cur->z;
            dist = dx * dx + dy * dy + dz * dz;
            restLen = cur->len;
            if (restLen * restLen < dist)
            {
                dist = SQRT(dist);
                dist = DIV((dist - restLen) << 12, dist);
                dx = dx * dist / 0x10000;
                dy = dy * dist / 0x10000;
                dz = dz * dist / 0x10000;
                cur->vx += dx;
                cur->vy += dy;
                cur->vz += dz;
                next->vx -= dx;
                next->vy -= dy;
                next->vz -= dz;
            }
        }
    }
}

/* Builds a mesh from triangles and puts it behind `list`. It moves with its parent. */
struct SpinMesh *spin_mesh_build(struct SpinMesh *list, struct SpinMesh *parent, struct MeshTri *tris,
                                 s32 count)
{
    const struct Vec3 *verts[32];
    u8 masks[4];
    s32 vertCount;
    s32 i;
    s32 j;
    u32 size;
    struct SpinMesh *mesh;
    struct MeshVertex *vtx;
    struct MeshFace *faces;

    vertCount = 0;
    for (i = 0; i < count; i++)
    {
        vertCount = mesh_add_vertex(verts, tris[i].v[0], vertCount);
        vertCount = mesh_add_vertex(verts, tris[i].v[1], vertCount);
        vertCount = mesh_add_vertex(verts, tris[i].v[2], vertCount);
    }
    mesh = heap_alloc_block(1,
                            vertCount * sizeof(struct MeshVertex) +
                                (size = count * sizeof(struct MeshFace) + sizeof(struct SpinMesh)),
                            gTagObj3C);
    mesh->faceCount = count;
    mesh->vertexCount = vertCount;
    mesh->parent = parent;
    mesh->x = 0;
    mesh->y = 0;
    mesh->z = 0;
    mesh->angleX = 0;
    mesh->angleY = 0;
    mesh->angleZ = 0;
    if (list != NULL)
    {
        mesh->next = list->next;
        list->next = mesh;
    }
    else
    {
        mesh->next = NULL;
    }
    vtx = mesh->verts;
    for (j = 0; j < vertCount; j++)
        vtx[j].src = verts[j];
    faces = (struct MeshFace *)&vtx[vertCount];
    memcpy(masks, gLowBitMasks4, sizeof masks);
    for (j = 0; j < count; j++)
    {
        struct MeshFaceDef *def = tris[j].def;

        faces[j].half = masks[def->size];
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
struct OamNode *spin_mesh_emit_oam(struct SpinMesh *mesh, struct OamNode *oam, s32 n)
{
    s32 pos[3];
    struct SpinMesh *p;
    s32 i;
    struct MeshFace *face;
    s32 count;
    struct OamAffineParams *affine;

    if (gLightShadeCtx == NULL)
        return oam;
    for (; mesh != NULL; mesh = mesh->next)
    {
        struct MeshVertex *verts;

        pos[0] = mesh->x;
        pos[1] = mesh->y;
        pos[2] = mesh->z;
        for (p = mesh->parent; p != NULL; p = p->parent)
        {
            spin_rotate(&pos[1], &pos[2], p->angleX);
            spin_rotate(&pos[2], &pos[0], p->angleY);
            spin_rotate(&pos[0], &pos[1], p->angleZ);
            pos[0] += p->x;
            pos[1] += p->y;
            pos[2] += p->z;
        }
        if (pos[2] <= 0x7FFF)
            continue;
        if (pos[2] > 0x100000)
            continue;

        verts = mesh->verts;
        i = mesh->vertexCount;
        while (i-- > 0)
        {
            struct MeshVertex *v = &verts[i];

            v->pos = *v->src;
            for (p = mesh; p != NULL; p = p->parent)
            {
                spin_rotate(&v->pos.y, &v->pos.z, p->angleX);
                spin_rotate(&v->pos.z, &v->pos.x, p->angleY);
                spin_rotate(&v->pos.x, &v->pos.y, p->angleZ);
            }
        }

        count = mesh->faceCount;

        i = count;
        face = (struct MeshFace *)&verts[mesh->vertexCount] + count;
        while (i-- > 0)
        {
            struct Vec3 *a;
            struct Vec3 *b;
            struct Vec3 *c;
            s32 x;
            s32 y;
            s32 bx;
            s32 by;
            s32 cx;
            s32 cy;
            s32 dx1;
            s32 dy1;
            s32 dx2;
            s32 dy2;
            s32 area;
            s32 s;
            s32 pa;
            s32 pb;
            s32 pc;
            s32 pd;
            s32 pal;

            face--;
            a = face->v[0];
            b = face->v[1];
            c = face->v[2];
            x = a->x;
            y = a->y;
            bx = b->x;
            by = b->y;
            cx = c->x;
            cy = c->y;
            dx1 = (bx - x) / 2;
            dy1 = (by - y) / 2;
            dx2 = (cx - x) / 2;
            dy2 = (cy - y) / 2;
            area = (dy2 * dx1 - dy1 * dx2) / 256 * 32;
            if (area <= 0)
                continue;
            x = (bx + cx) / 2 - face->half * 256;
            y = (by + cy) / 2 - face->half * 256;
            x = DIV((x + pos[0] - 0x7800) * 256, pos[2]) + 0x78;
            y = DIV((y + pos[1] - 0x5000) * 256, pos[2]) + 0x50;
            if (x < -0x20 || y < -0x20 || x > 0x110 || y > 0xC0)
                continue;
            s = face->half * pos[2] / 16;
            pa = DIV(s * dy2, area);
            if (pa > 0x7FFF)
                continue;
            if (pa < -0x7FFF)
                continue;
            pb = DIV(s * -dx2, area);
            if (pb > 0x7FFF)
                continue;
            if (pb < -0x7FFF)
                continue;
            pc = DIV(s * -dy1, area);
            if (pc > 0x7FFF)
                continue;
            if (pc < -0x7FFF)
                continue;
            pd = DIV(dx1 * s, area);
            if (pd > 0x7FFF)
                continue;
            if (pd < -0x7FFF)
                continue;
            affine = OAM_AFFINE(n);

            affine->pa = pa;
            affine->pb = pb;
            affine->pc = pc;
            affine->pd = pd;
            if (mesh->shaded)
                pal = light_obj_palette_for_shade(face->palette, mesh_face_shade(face));
            else
                pal = light_obj_palette_for_shade(face->palette, 0);
            oam->attr0 = (y & 0xFF) | 0x300;
            oam->attr1 = (x & 0x1FF) | (face->size << 14) | (n << 9);
            n++;
            oam->attr2 = (pal << 12) | face->tile;
            oam->key = (pos[2] + (a->z + b->z + c->z) / 2) >> 8;
            oam->attr3 = 0;
            oam = oam->next;
        }
    }
    return oam;
}

/* The light and its palettes, made on first use. */
struct LightCtx *light_ctx_get_or_alloc(void)
{
    if (gLightShadeCtx == NULL)
    {
        gLightShadeCtx = heap_alloc_block(1, sizeof(struct LightCtx), gTagOb3l);
        MEM_FILL(0, gLightShadeCtx, 0x60);
        gLightShadeCtx->min = -0x10;
        gLightShadeCtx->max = 0x10;
        gLightShadeCtx->start = 0;
        gLightShadeCtx->end = 0x10;
    }
    return gLightShadeCtx;
}

/* Shade of a face: from min when it is turned away from the light to max when it looks at it. */
s32 mesh_face_shade(struct MeshFace *face)
{
    struct Vec3 *a = face->v[0];
    struct Vec3 *b = face->v[1];
    struct Vec3 *c = face->v[2];
    s32 ux = (b->x - a->x) / 128;
    s32 uy = (b->y - a->y) / 128;
    s32 uz = (b->z - a->z) / 128;
    s32 vx = (c->x - a->x) / 128;
    s32 vy = (c->y - a->y) / 128;
    s32 vz = (c->z - a->z) / 128;
    s32 nx = (uy * vz - vy * uz) / 2;
    s32 ny = (uz * vx - ux * vz) / 2;
    s32 nz = (ux * vy - vx * uy) / 2;
    s32 lx = (0x7800 - gLightShadeCtx->x) / 128;
    s32 ly = (0x5000 - gLightShadeCtx->y) / 128;
    s32 lz = -gLightShadeCtx->z / 128;
    s32 len;
    s32 lo;
    s32 d;
    s32 dot;
    s32 hi;

    /* Product of both squared lengths, multiplied in place. */
    len = (nx * nx + ny * ny + nz * nz) / 256;
    len *= (lx * lx + ly * ly + lz * lz) / 256;
    len = SQRT(len);
    /* The dot product is computed before the division routine's address. */
    dot = nx * lx + ny * ly + nz * lz;
    d = DIV(dot, len);
    lo = gLightShadeCtx->min;
    hi = gLightShadeCtx->max;
    return (d + 256) * (hi - lo) / 512 + lo;
}

/* An OBJ palette with the colours of pal at a shade below 0 (darker) or above (lighter): one that has
 * them already, or a free one. Returns -1 when all are taken. */
s32 light_obj_palette_for_shade(const u16 *pal, s32 shade)
{
    s32 slot = -1;
    s32 i;
    u16 *dst;
    u32 factor;
    u32 addRB;
    u32 addG;
    u32 color;
    u32 rb;
    u32 g;
    s32 n;

    i = gLightShadeCtx->end;
    while (i-- != gLightShadeCtx->start)
    {
        if (gLightShadeCtx->src[i] == NULL)
            slot = i;
        else if (gLightShadeCtx->src[i] == pal && gLightShadeCtx->shade[i] == shade)
            return i;
    }
    if (slot < 0)
        return -1;
    dst = OBJ_PALETTE(slot);
    gLightShadeCtx->src[slot] = pal;
    gLightShadeCtx->shade[slot] = shade;
    gSys.objPalDirty |= 1 << slot;
    if (shade == 0)
    {
        MEM_COPY(pal, dst, 0x20);
    }
    else
    {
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
        for (n = 0; n < 16; n++)
        {
            color = pal[n];
            rb = color & 0x7C1F;
            g = color & 0x3E0;
            dst[n] = (((rb * factor + addRB) >> 5) & 0x7C1F) | (((g * factor + addG) >> 5) & 0x3E0);
        }
    }
    return slot;
}

void light_ctx_free(void)
{
    heap_free(gLightShadeCtx);
    gLightShadeCtx = NULL;
}

void light_ctx_clear_pal_slots(void)
{
    MEM_FILL(0, gLightShadeCtx->src, sizeof gLightShadeCtx->src);
}

/* Removes a mesh and those that move with it from the list; key NULL frees the whole list. Returns the
 * new head. */
struct SpinMesh *spin_mesh_remove(struct SpinMesh *head, struct SpinMesh *key)
{
    struct SpinMesh *cur;
    struct SpinMesh *node;
    struct SpinMesh *next;
    struct SpinMesh *prev;

    if (key == NULL)
    {
        struct SpinMesh *all;

        all = head;
        while (all != NULL)
        {
            next = all->next;
            heap_free(all);
            all = next;
        }
        return NULL;
    }
    for (cur = head; cur != NULL; cur = cur->next)
    {
        if (key == cur->parent)
            spin_mesh_mark_children(head, cur);
        else if (key == cur)
            cur->faceCount = -1;
    }
    prev = NULL;
    for (node = head; node != NULL; node = next)
    {
        next = node->next;
        if (node->faceCount < 0)
        {
            if (prev != NULL)
                prev->next = next;
            else
                head = next;
            heap_free(node);
        }
    }
    return head;
}

/* Marks a mesh and those that move with it for removal. */
void spin_mesh_mark_children(struct SpinMesh *head, struct SpinMesh *key)
{
    struct SpinMesh *node;

    for (node = head; node != NULL; node = node->next)
    {
        if (key == node->parent)
            spin_mesh_mark_children(head, node);
        else if (key == node)
            node->faceCount = -1;
    }
}
