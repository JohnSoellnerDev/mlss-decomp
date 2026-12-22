/* Effect scene: the scrolling tile ring with its ground lookups, the effect scene setup, and
 * the drop, banner and sliding-sprite effects. */

#include "global.h"
#include "struct/vec2.h"
#include "struct/child_obj.h"
#include "struct/tile_ring.h"
#include "struct/obj_vtable.h"
#include "struct/sys.h"
#include "struct/vt_slot.h"
#include "effect/banner_effects.h"
#include "effect/effect_scene.h"
#include "system/agb_main.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/sprite_nodes.h"
#include "system/ram_routines.h"
#include "system/class_list.h"
#include "agb/libagbsyscall.h"
#include "struct/obj_list_head.h"
#include "struct/base_obj.h"
#include "globals.h"
#include "struct/sprite.h"

struct Sprite;

struct EffectObj
{
    u32 unk00;
    s32 unk04;
    s32 unk08;
    struct Sprite *unk0C;
    s32 unk10;
    s32 unk14; /* position X, 8.8 fixed point */
    s32 unk18; /* position Y */
    s32 unk1C; /* previous position X (saved by obj_effect_child_method) */
    s32 unk20; /* previous position Y */
    s32 unk24;
    s32 unk28;
    s32 unk2C;
    s32 unk30;
    u32 unk34;
    u32 unk38;
    u32 unk3C;
    u32 unk40; /* the tween obj_start_tween runs and obj_tween_step advances */
    s32 unk44;
    u8 filler48[0x4C - 0x48];
    u32 unk4C;
    u32 unk50;
    u32 unk54;
    u32 unk58;
    u8 filler5C[0x68 - 0x5C];
    u16 unk68; /* step of obj_tween_state's sequence */
    u8 filler6A[0x6C - 0x6A];
    u32 unk6C;
    u32 unk70; /* vertical speed: obj_step_bounce adds it to unk78 every frame */
    u32 unk74;
    u32 unk78; /* height, kept between 0x5800 (floor) and 0x7800 (ceiling) */
    u32 unk7C;
    u8 filler80[0x88 - 0x80];
    u32 unk88;
};

extern const u8 gTileBufferTag[];
extern void (*gRamDecompressRoutine)(const void *src, void *dst);

/* Sets up the tile ring for a packed map: unpacks the map into a heap buffer, allocates the per-column table, and fills the ring's 32x32 tiles from the map at the camera's tile position (x, y in pixels).
 * Takes the same arguments as obj_fill_tilemap32; surfaces goes unused, as the column table is allocated here. */
void obj_setup_tiles(struct TileRing *ring, const void *packedMap, s16 mapW, s16 mapH, s32 x, s32 y,
                     s32 vramDest, u32 *surfaces)
{
    struct RingCursor cursor;
    s32 row;
    s32 col;
    u16 **pMapBuf;
    u32 **pColTable;

    ring->srcMap = (u16 *)packedMap;
    pMapBuf = &ring->mapBuf;
    *pMapBuf = heap_alloc((s16)mapH * (s16)mapW * 2, 1, gTileBufferTag, 0);
    pColTable = &ring->surfaces;
    *pColTable = heap_alloc((s16)mapW * 4, 1, gTileBufferTag, 0);
    gRamDecompressRoutine(packedMap, ring->mapBuf);
    ring->srcMap = ring->mapBuf;
    ring->vramDest = vramDest;
    ring->mapW = mapW;
    ring->mapH = mapH;
    ring->lastX = x;
    ring->lastY = y;
    ring->tileCol = x / 8;
    ring->tileRow = y / 8;
    ring->cursor.col = ring->tileCol;
    ring->cursor.row = ring->tileRow;
    obj_build_tile_table(ring);
    cursor = ring->cursor;
    for (row = 0; row < 32; row++)
    {
        for (col = 0; col < 32; col++)
        {
            ring->ring[cursor.row * 32 + cursor.col] =
                ring->srcMap[(ring->tileRow + row) * ring->mapW + (col + ring->tileCol)];
            cursor.col++;
        }
        cursor.row++;
    }
}

/* Fills the whole 32x32 tile ring from srcMap (mapW x mapH tiles, already unpacked) at the camera's
 * tile position (x, y in pixels), and sets the ring's position and cursor to match. obj_setup_tiles
 * does the same after unpacking. */
void obj_fill_tilemap32(struct TileRing *ring, u16 *srcMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 vramDest,
                        u32 *surfaces)
{
    struct RingCursor cursor;
    s32 row;
    s32 col;

    ring->srcMap = srcMap;
    ring->vramDest = vramDest;
    ring->surfaces = surfaces;
    ring->mapW = mapW;
    ring->mapH = mapH;
    ring->lastX = x;
    ring->lastY = y;
    ring->tileCol = x / 8;
    ring->tileRow = y / 8;
    ring->cursor.col = ring->tileCol;
    ring->cursor.row = ring->tileRow;
    cursor = ring->cursor;
    for (row = 0; row < 32; row++)
    {
        for (col = 0; col < 32; col++)
        {
            ring->ring[cursor.row * 32 + cursor.col] =
                ring->srcMap[(ring->tileRow + row) * ring->mapW + (col + ring->tileCol)];
            cursor.col++;
        }
        cursor.row++;
    }
}

/* Scrolls the tile ring to the new camera position (x, y in pixels): each tile column or row that scrolls
 * into view is copied from the source map into the ring, wrapping around the ring's 32x32 tiles, and the
 * ring's cursor moves with it. */
void obj_scroll_tile_ring(struct TileRing *obj, u32 x, u32 y)
{
    struct RingCursor cursor;
    s32 i;

    if (x > obj->lastX)
    {
        while ((x >> 3) != obj->tileCol)
        {
            u16 srcCol = (obj->tileCol + 0x20) % obj->mapW;
            u16 srcRow = obj->tileRow % obj->mapH;

            cursor = obj->cursor;
            cursor.col += 32;
            for (i = 0; i < 32; i++)
            {
                obj->ring[cursor.row * 32 + cursor.col] = obj->srcMap[(s16)srcRow * obj->mapW + (s16)srcCol];
                cursor.row++;
                srcRow = ((s16)srcRow + 1) % obj->mapH;
            }
            obj->cursor.col++;
            obj->tileCol++;
        }
    }
    else if (x < obj->lastX)
    {
        while ((x >> 3) != obj->tileCol)
        {
            u16 srcCol = (obj->tileCol - 1) % obj->mapW;
            u16 srcRow = obj->tileRow % obj->mapH;

            cursor = obj->cursor;
            cursor.col--;
            for (i = 0; i < 32; i++)
            {
                obj->ring[cursor.row * 32 + cursor.col] = obj->srcMap[(s16)srcRow * obj->mapW + (s16)srcCol];
                cursor.row++;
                srcRow = ((s16)srcRow + 1) % obj->mapH;
            }
            obj->cursor.col--;
            obj->tileCol--;
        }
    }

    if (y > obj->lastY)
    {
        while ((y >> 3) != obj->tileRow)
        {
            u16 srcCol = obj->tileCol % obj->mapW;
            u16 srcRow = (obj->tileRow + 0x20) % obj->mapH;

            cursor = obj->cursor;
            cursor.row += 32;
            for (i = 0; i < 32; i++)
            {
                obj->ring[cursor.row * 32 + cursor.col] = obj->srcMap[(s16)srcRow * obj->mapW + (s16)srcCol];
                cursor.col++;
                srcCol = ((s16)srcCol + 1) % obj->mapW;
            }
            obj->cursor.row++;
            obj->tileRow++;
        }
    }
    else if (y < obj->lastY)
    {
        while ((y >> 3) != obj->tileRow)
        {
            u16 srcCol = obj->tileCol % obj->mapW;
            u16 srcRow = (obj->tileRow - 1) % obj->mapH;

            cursor = obj->cursor;
            cursor.row--;
            for (i = 0; i < 32; i++)
            {
                obj->ring[cursor.row * 32 + cursor.col] = obj->srcMap[(s16)srcRow * obj->mapW + (s16)srcCol];
                cursor.col++;
                srcCol = ((s16)srcCol + 1) % obj->mapW;
            }
            obj->cursor.row--;
            obj->tileRow--;
        }
    }

    obj->lastX = x;
    obj->lastY = y;
    obj->tileCol = obj->lastX / 8;
    obj->tileRow = obj->lastY / 8;
}

/* Per-column surface entry (obj_build_tile_table): the first tilemap row from the top whose
 * tile is ground, and what shape its top has. */
struct RowClass
{
    u32 row : 8;   /* 0-31, or 32 when the column has no ground */
    u32 kind : 4;  /* enum SurfaceKind */
    u32 rest : 20;
};

enum SurfaceKind
{
    SURFACE_SOLID = 0,            /* flat-topped ground, or no ground at all */
    SURFACE_SLOPE = 1,            /* one-tile slope: tiles 0xCF, 0xF0, 0x1EF, 0x210 */
    SURFACE_SLOPE_FLIPPED = 2,
    SURFACE_SLOPE2_B_FLIPPED = 3, /* second tile of a two-tile slope: 0xF2, 0x1A7 */
    SURFACE_SLOPE2_A_FLIPPED = 4, /* first tile of a two-tile slope: 0xF1, 0x1A6 */
    SURFACE_SLOPE2_A = 5,
    SURFACE_SLOPE2_B = 6
};

/* Fields of a struct RowClass held in a u32 `e`, read byte-wise (row sign-extended) */
#define SURFACE_ROW(e) (((s8 *)&(e))[0])
#define SURFACE_KIND(e) (((s32)((u8 *)&(e))[1] << 28) >> 28)

#define TILEMAP_ROWS 32
#define TILE_NUM_MASK 0x3FF /* BG tilemap entry: tile number */
#define TILE_HFLIP 0x400    /* BG tilemap entry: horizontal flip */
#define OBJ_FREE_SELF 1     /* release flags: also free the object itself */

struct EffectChildTable
{
    u8 filler0[0x10];
    s16 ofs10;
    u16 filler12;
    void (*fn14)(void *self, void *pos);
    s16 ofs18;
    u16 filler1A;
    void (*fn1C)(void *self, u32 mode);
    u8 filler20[0x8];
    s16 ofs28;
    u16 filler2A;
    void (*fn2C)(void *self, u32 mode);
    s16 ofs30;
    u16 filler32;
    void (*fn34)(void *self, void *pos);
    s16 ofs38;
    u16 filler3A;
    void (*fn3C)(void *self);
    s16 ofs40;
    u16 filler42;
    void (*fn44)(void *self);
};

struct EffectChild
{
    u8 filler0[0x2C];
    struct EffectChildTable *table;
};

struct EffectWorld
{
    u8 filler0[0x24];
    s32 posX;
    s32 posY;
    struct TileRing *tilesA;
    struct TileRing *tilesB;
    u8 filler34[0x3C - 0x34];
    struct EffectChild *child;
};

extern u32 gClassEa60[];
extern u32 gClassEa78[];
extern u32 gClassE9e8[];

extern u32 gEffectStateClass[];
extern u32 gUnknownEffectStateTable[];
extern u32 gFrameUpdateClass[];
extern u32 gHeapTagListB[];
extern const u8 gHeapTagOtkdB[];
extern u32 gHeapTagMt7p[];
extern u32 gClassE980[];
extern struct EffectWorld *gEffectWorld;
extern const u8 gBgDecompBufferTag[];
extern u32 gClassE9a0[];

struct ChildVt4
{
    u8 filler0[4];
    struct ObjVtable *vtable;
};

struct EffectHead
{
    u32 a;
    u32 b;
    u32 c;
};

static inline void *obj_src_lookup(struct EffectObj *obj)
{
    return lookup_or_alloc_13b4(0, ((s16 *)obj)[3], -1, 1);
}

extern u32 gEffectTilesATag[];
extern u32 gEffectTilesBTag[];
extern u32 gEffectChildTag[];
extern u32 gEffectChildInit[];

/* Classifies the surface of a tile in map row `row`: solid for the solid tile codes, a slope (mirrored
   when the tile is flipped horizontally) for the slope codes. Any other tile is solid too, but with
   row set to TILEMAP_ROWS (no row). Returns the struct RowClass packed into a u32. */
u32 classify_tile_code(void *obj, u32 tile, s32 row)
{
    struct RowClass result;
    u16 code = tile;

    switch (code & TILE_NUM_MASK)
    {
    case 0xA5 ... 0xA6:
    case 0xC0 ... 0xC4:
        result.kind = SURFACE_SOLID;
        result.row = row;
        return *(u32 *)&result;
    case 0xCF:
    case 0xF0:
        if (code & TILE_HFLIP)
            result.kind = SURFACE_SLOPE_FLIPPED;
        else
            result.kind = SURFACE_SLOPE;
        result.row = row;
        return *(u32 *)&result;
    case 0xF1:
        if (code & TILE_HFLIP)
            result.kind = SURFACE_SLOPE2_A_FLIPPED;
        else
            result.kind = SURFACE_SLOPE2_A;
        result.row = row;
        return *(u32 *)&result;
    case 0xF2:
        if (code & TILE_HFLIP)
            result.kind = SURFACE_SLOPE2_B_FLIPPED;
        else
            result.kind = SURFACE_SLOPE2_B;
        result.row = row;
        return *(u32 *)&result;
    }
    result.kind = SURFACE_SOLID;
    result.row = TILEMAP_ROWS;
    return *(u32 *)&result;
}

/* Scans tilemap column `col` from the top for the first ground tile and returns its row and
 * surface kind (a slope's kind depends on its horizontal flip), or row 32 when there is none. */
u32 obj_classify_row(struct TileRing *obj, u32 col)
{
    struct RowClass result;
    s32 row;

    for (row = 0; row < TILEMAP_ROWS; row++)
    {
        u16 tile = obj->srcMap[obj->mapW * row + col];

        switch (tile & TILE_NUM_MASK)
        {
        case 0xA3 ... 0xA6:
        case 0xB2:
        case 0xC0 ... 0xC4:
        case 0x180 ... 0x181:
        case 0x1C0:
        case 0x1C7:
        case 0x1E0 ... 0x1E2:
        case 0x1EA ... 0x1ED:
        case 0x26E:
        case 0x28C ... 0x28D:
            result.kind = SURFACE_SOLID;
            result.row = row;
            return *(u32 *)&result;
        case 0xCF:
        case 0xF0:
        case 0x1EF:
        case 0x210:
            if (tile & TILE_HFLIP)
                result.kind = SURFACE_SLOPE_FLIPPED;
            else
                result.kind = SURFACE_SLOPE;
            result.row = row;
            return *(u32 *)&result;
        case 0xF1:
        case 0x1A6:
            if (tile & TILE_HFLIP)
                result.kind = SURFACE_SLOPE2_A_FLIPPED;
            else
                result.kind = SURFACE_SLOPE2_A;
            result.row = row;
            return *(u32 *)&result;
        case 0xF2:
        case 0x1A7:
            if (tile & TILE_HFLIP)
                result.kind = SURFACE_SLOPE2_B_FLIPPED;
            else
                result.kind = SURFACE_SLOPE2_B;
            result.row = row;
            return *(u32 *)&result;
        }
    }
    result.kind = SURFACE_SOLID;
    result.row = TILEMAP_ROWS;
    return *(u32 *)&result;
}

/* Returns the ground's y in pixels under x = pos (24.8 fixed point): the top row of the column's
 * surface entry (obj_build_tile_table, columns wrap at mapW) times 8, plus how far the
 * slope's top has dropped at x within the tile. */
s16 view_coord(struct TileRing *obj, s32 pos)
{
    s32 x = pos >> 8;
    u32 surface;

    surface = obj->surfaces[(s16)(((u32)x >> 3) % obj->mapW)];
    switch (SURFACE_KIND(surface))
    {
    case SURFACE_SOLID:
        return SURFACE_ROW(surface) * 8;
    case SURFACE_SLOPE: /* 0 to 7 */
    {
        s32 top = SURFACE_ROW(surface) * 8;

        return (top + x % 8);
    }
    case SURFACE_SLOPE_FLIPPED: /* 8 to 1 */
    {
        s32 top = SURFACE_ROW(surface) * 8 + 8;

        return (top - x % 8);
    }
    case SURFACE_SLOPE2_B_FLIPPED: /* 8 to 5 */
    {
        s32 top = SURFACE_ROW(surface) * 8;
        s32 rise = x % 8 / 2 - 8;

        return (top - rise);
    }
    case SURFACE_SLOPE2_A_FLIPPED: /* 4 to 1 */
    {
        s32 top = SURFACE_ROW(surface) * 8 + 4;

        return (top - x % 8 / 2);
    }
    case SURFACE_SLOPE2_A: /* 0 to 3 */
    {
        s32 top = SURFACE_ROW(surface) * 8;

        return (top + x % 8 / 2);
    }
    case SURFACE_SLOPE2_B: /* 4 to 7 */
    {
        s32 top = SURFACE_ROW(surface) * 8;
        s32 drop = x % 8 / 2 + 4;

        return (top + drop);
    }
    }
    return SURFACE_ROW(surface) * 8;
}

/* Scans the tilemap column at x down from row y >> 3 for the first ground tile (inlined copy of
   scan_classify_rows_up). */
static inline u32 scan_rows_from(struct TileRing *obj, u32 x, u32 y)
{
    s32 row;
    u32 result;
    s16 col = (x >> 3) % obj->mapW;

    for (row = y >> 3; row < TILEMAP_ROWS; row++)
    {
        u32 tile = obj->srcMap[(obj->mapW * row) + (x >> 3)];

        result = classify_tile_code(obj, (u16)tile, row);
        if (SURFACE_ROW(result) != TILEMAP_ROWS)
            goto found;
    }
found:
    return result;
}

s16 scan_special_run(struct TileRing *obj, s32 xpos, s32 ypos)
{
    s32 x = xpos >> 8;
    u32 surface;

    surface = scan_rows_from(obj, x, (ypos >> 8) - 0x18);
    switch (SURFACE_KIND(surface))
    {
    case SURFACE_SOLID:
        return SURFACE_ROW(surface) * 8;
    case SURFACE_SLOPE: /* 0 to 7 */
    {
        s32 top = SURFACE_ROW(surface) * 8;

        return (top + x % 8);
    }
    case SURFACE_SLOPE_FLIPPED: /* 8 to 1 */
    {
        s32 top = SURFACE_ROW(surface) * 8 + 8;

        return (top - x % 8);
    }
    case SURFACE_SLOPE2_B_FLIPPED: /* 8 to 5 */
    {
        s32 top = SURFACE_ROW(surface) * 8;
        s32 rise = x % 8 / 2 - 8;

        return (top - rise);
    }
    case SURFACE_SLOPE2_A_FLIPPED: /* 4 to 1 */
    {
        s32 top = SURFACE_ROW(surface) * 8 + 4;

        return (top - x % 8 / 2);
    }
    case SURFACE_SLOPE2_A: /* 0 to 3 */
    {
        s32 top = SURFACE_ROW(surface) * 8;

        return (top + x % 8 / 2);
    }
    case SURFACE_SLOPE2_B: /* 4 to 7 */
    {
        s32 top = SURFACE_ROW(surface) * 8;
        s32 drop = x % 8 / 2 + 4;

        return (top + drop);
    }
    }
    return SURFACE_ROW(surface) * 8;
}

/* Returns the slope step (0, +-0x10 or +-0x20) of the surface kind that the tile column at
   pos has in surfaces (see enum SurfaceKind). */
s32 tile_step_by_mode(struct TileRing *obj, s32 pos)
{
    u32 entry;
    s32 kind;

    entry = obj->surfaces[(s16)(((u32)(pos >> 8) >> 3) % obj->mapW)];
    kind = SURFACE_KIND(entry);
    switch (kind)
    {
    case SURFACE_SOLID:
        return 0;
    case SURFACE_SLOPE:
        return 0x20;
    case SURFACE_SLOPE_FLIPPED:
        return -0x20;
    case SURFACE_SLOPE2_B_FLIPPED:
    case SURFACE_SLOPE2_A_FLIPPED:
        return -0x10;
    case SURFACE_SLOPE2_A:
    case SURFACE_SLOPE2_B:
        return 0x10;
    }
    return 0;
}

/* Returns the 8-bit angle of the view line between two positions x and y on obj's view: the rows at x and y
 * are projected with view_coord, and arc_tan2 turns their offset and the horizontal span (y - x) into an angle. */
s32 view_angle(struct TileRing *obj, s32 x, s32 y)
{
    u16 rowX = view_coord(obj, x);
    s16 rowY = view_coord(obj, y);
    s32 dx = ((y - x) << 8) >> 16;
    s32 dy = rowY - (s16)rowX;

    return (arc_tan2(dx, (s16)dy) << 16) >> 24;
}

/* Fills the per-column surface table (surfaces) with obj_classify_row's entry
 * for each tile column. */
void obj_build_tile_table(struct TileRing *obj)
{
    u32 *table;
    u32 *entry;
    s32 col;

    for (col = 0; col < obj->mapW; col++)
    {
        table = obj->surfaces;
        entry = (u32 *)(col * 4 + (u32)table);
        *entry = obj_classify_row(obj, col);
    }
}

u32 scan_classify_rows_down(struct TileRing *obj, u32 x, u32 y)
{
    s32 row;
    u32 result;
    s16 col = (x >> 3) % obj->mapW;

    for (row = y >> 3; row > 0; row--)
    {
        u16 tile = obj->srcMap[obj->mapW * row + (x >> 3)];

        result = classify_tile_code(obj, tile & TILE_NUM_MASK, row);
        if ((s8)result != TILEMAP_ROWS)
            return result;
    }
    return result;
}

u32 scan_classify_rows_up(struct TileRing *obj, u32 x, u32 y)
{
    s32 row;
    u32 result;
    s16 col = (x >> 3) % obj->mapW;

    for (row = y >> 3; row < TILEMAP_ROWS; row++)
    {
        u16 tile = obj->srcMap[(obj->mapW * row) + (x >> 3)];
        result = classify_tile_code(obj, tile, row);
        if (SURFACE_ROW(result) != TILEMAP_ROWS)
        {
            return result;
        }
    }

    return result;
}

/* Returns the surface entry (surfaces) of the tile column at x (8 units per tile column; columns wrap
   at mapW). */
u32 tile_col_entry(struct TileRing *obj, u32 x)
{
    return obj->surfaces[(s16)((x >> 3) % obj->mapW)];
}

/* Copies the object's 0x800-byte tilemap to VRAM at vramDest with DMA3. */
void dma3_copy_tilemap(struct TileRing *obj)
{
    DmaCopy32(3, obj, obj->vramDest, 0x800);
}

/* Frees the object's two tile buffers (mapBuf and the per-column surface table surfaces), if
 * they are allocated, and clears their pointers. */
void obj_free_tile_bufs(struct TileRing *obj)
{
    if (obj->mapBuf != NULL)
    {
        heap_free_a(obj->mapBuf);
        obj->mapBuf = NULL;
    }
    if (obj->surfaces != NULL)
    {
        heap_free_a(obj->surfaces);
        obj->surfaces = NULL;
    }
}

/* Frees the tile buffers of obj, then obj itself when flags bit 0 is set. */
void obj_free_tiles(struct TileRing *obj, u32 flags)
{
    obj_free_tile_bufs(obj);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Forgets the object's two tile buffers (mapBuf and surfaces) without freeing them; see
 * obj_free_tile_bufs. */
struct TileRing *obj_clear_tile_ptrs(struct TileRing *obj)
{
    obj->mapBuf = NULL;
    obj->surfaces = NULL;
    return obj;
}

struct ObjVtableB
{
    u8 filler0[0x10];
    s16 thisOffset;
    u16 filler12;
    u32 (*fn)(void *self, void *arg);
};

static inline void obj_task_teardown(struct EffectObj *obj)
{
    struct ChildVt4 *child;

    obj->unk18 = (s32)gClassE980;
    if (obj->unk1C != 0)
    {
        task_remove((void *)obj->unk1C, 3);
    }
    child = (struct ChildVt4 *)obj->unk20;
    if (child != NULL)
    {
        child->vtable->slot8.fn((u8 *)child + child->vtable->slot8.offset, 3);
    }
    task_remove((struct Task *)obj, 3);
}

/* Per-frame task of a gClassE980 effect: Select (newly pressed) tears it down at once; otherwise it runs
 * its child's (unk20) update method with obj, and tears it down when that says it's done (nonzero). */
void obj_task_update(struct EffectObj *obj)
{
    struct Sys *sys = &gSys;
    struct ChildVt4 *child;
    struct ObjVtableB *vtable;

    // gSys.keys[0].pressed: the keys newly pressed this frame
    if ((sys->keys[0].pressed & SELECT_BUTTON) != 0)
    {
        if (obj == NULL)
        {
            return;
        }
        obj_task_teardown(obj);
        return;
    }
    child = (struct ChildVt4 *)obj->unk20;
    vtable = (struct ObjVtableB *)child->vtable;
    if (vtable->fn((u8 *)child + vtable->thisOffset, obj) == 0)
    {
        return;
    }
    if (obj == NULL)
    {
        return;
    }
    obj_task_teardown(obj);
}

/* Per-frame object pass: updates the object list, sorts its sprite nodes, emits their OAM entries
 * and keeps the OAM write position (gSys.oamCur) for the next frame. */
void update_objects_frame(void)
{
    struct Sys *sys;
    struct ObjListHead *list;
    u16 *oam;

    sys = &gSys;
    oam = sys->oamCur;
    update_obj_list();
    obj_list_pass_0a8c();
    gSpriteSortRoutine(gObjLists.buf3C, gObjLists.buf3C + 0xA14);
    list = &gObjLists;
    oam = gSpriteEmitRoutine(list->buf3C, oam);
    sys->oamCur = oam;
}

/* Releases a gClassE980 effect: switches its class to gClassE980, removes the task linked at unk1C (mode 3),
 * tells its child at unk20 to release itself (mode 3), then removes the effect's own task with `kind`. */
void effect_release_cls980(struct EffectObj *obj, u32 kind)
{
    struct ChildVt4 *child;

    obj->unk18 = (s32)gClassE980;
    if (obj->unk1C != 0)
    {
        task_remove((void *)obj->unk1C, 3);
    }
    child = (struct ChildVt4 *)obj->unk20;
    if (child != NULL)
    {
        child->vtable->slot8.fn((u8 *)child + child->vtable->slot8.offset, 3);
    }
    task_remove((struct Task *)obj, kind);
}

/* Constructor for an effect object: links it into the task list with gClassE980, allocates a 0x1C-byte
 * child linked both ways to it (class gFrameUpdateClass), gives it an 8-byte block at unk20, clears its
 * counters, and fades the screen to black (BLDCNT and BLDY). */
struct EffectObj *effect_ctor_cls980(struct EffectObj *obj, u8 kind, const u8 *tag)
{
    struct EffectObj *child;

    task_insert((struct Task *)obj, kind, tag);
    obj->unk18 = (s32)gClassE980;
    child = heap_alloc2(0x1c, 1, gHeapTagOtkdB, 0);
    task_insert((struct Task *)child, 8, gHeapTagOtkdB);
    child->unk18 = (s32)gFrameUpdateClass;
    obj->unk1C = (s32)child;
    child->unk14 = (s32)obj;
    obj->unk20 = (s32)obj_init_class_ea30(heap_alloc2(8, 1, (const u8 *)gHeapTagMt7p, 0));
    obj->unk24 = 0;
    obj->unk28 = 0;
    obj->unk40 = 0;
    obj->unk44 = 0;
    REG_BUF_BLDCNT = BLDCNT_TGT1_BG_ALL | BLDCNT_TGT1_OBJ | BLDCNT_EFFECT_DARKEN;
    REG_BUF_BLDY = 0x1f;
    return obj;
}

/* Sets up the effect scene's backgrounds: decompresses the BG tiles (gSceneBgGfxPack + 0x81F4) to
   VRAM char block 0, loads the BG palettes into the shadow (gBgPaletteShadow) with a new backdrop
   colour, points BG1 at screen block 23 and BG3 at block 29, turns both on in the DISPCNT shadow
   and marks BG palettes 0-14 dirty. gRamDecompressRoutine is the RAM copy of the decompressor.
   scene is not used. */
void init_bg_gfx(struct EffectWorld *scene)
{
    const u8 *packed = gSceneBgGfxPack + 0x81F4;
    u8 *tiles = heap_alloc(read_varlen_plus1(packed), 1, gBgDecompBufferTag, 0);

    gRamDecompressRoutine(packed, tiles);
    CpuFastCopy(tiles, (void *)VRAM, 0x8000);
    if (tiles != NULL)
    {
        heap_free_a(tiles);
    }
    CpuFastCopy(gScenePaletteA, gBgPaletteShadow, 0x200);
    *(u16 *)gBgPaletteShadow = 0x190; /* backdrop colour */
    {
        /* the BG1CNT and BG3CNT shadows */

        REG_BUF_BG1CNT = BGCNT_SCREENBASE(23) | BGCNT_PRIORITY(1);
        REG_BUF_BG3CNT = BGCNT_SCREENBASE(29) | BGCNT_PRIORITY(2);
    }
    REG_BUF_DISPCNT |= DISPCNT_BG1_ON | DISPCNT_BG3_ON;
    gSys.bgPalDirty |= 0x7FFF;
}

/* Returns 1 if `other` lies inside obj's view box: X from obj->unk24 - 0x2000 to obj->unk24 + 0x11000,
   Y from obj->unk28 to obj->unk28 + 0xA000 (fixed-point, 1/256 px). Returns 0 otherwise. */
u32 pos_in_view_box(struct EffectObj *obj, struct EffectObj *other)
{
    if (other->unk14 < obj->unk24 + -0x2000)
    {
        return 0;
    }
    if (other->unk14 > obj->unk24 + 0x11000)
    {
        return 0;
    }
    if (other->unk18 < obj->unk28)
    {
        return 0;
    }
    if (other->unk18 > obj->unk28 + 0xA000)
    {
        return 0;
    }
    return 1;
}

/* Adds a task of the given kind with its data to an effect object, sets the object's class word (unk18) to
 * the frame-update class, and returns the object. */
void *obj_add_task(struct EffectObj *obj, u8 kind, const u8 *tag)
{
    task_insert((struct Task *)obj, kind, tag);
    obj->unk18 = (s32)gFrameUpdateClass;
    return obj;
}

/* One frame of motion: advances x by its speed, advances y by its speed plus unk10, then stops y at
   the ground under x (view_coord, in 1/256 units) so it never falls past it. */
void obj_step_clamped(struct EffectObj *obj)
{
    s32 groundLimit;

    obj->unk14 += obj->unk24;
    obj->unk18 += obj->unk28 + obj->unk10;
    groundLimit = view_coord((struct TileRing *)obj->unk30, obj->unk14) << 8;
    if (obj->unk18 > groundLimit)
    {
        obj->unk18 = groundLimit;
    }
}

/* Empty callback: a slot in a handler table that does nothing (same as stub_nop_080514BE). */
void stub_nop_08161ff8(void)
{
}

/* Sets up an effect child from a template at src: copies its head, starts the position and velocity from
 * the template's halfwords, looks up its source and claims its object slots (bank in the high 4 bits of
 * the template's word 3, index in the low 12). The child keeps parent. */
struct EffectChild *obj_init_ex(struct EffectObj *obj, void *src, void *parent, s32 extra)
{
    s32 slot_mask;
    s32 x;
    s32 bank;
    u16 index;

    obj->unk2C = (s32)gClassE9e8;
    obj->unk10 = extra;
    *(struct EffectHead *)obj = *(struct EffectHead *)src;
    obj->unk0C = NULL;
    obj->unk14 = obj->unk1C = ((s16 *)obj)[0] << 8;
    obj->unk18 = obj->unk20 = ((s16 *)obj)[1] << 8;
    obj->unk24 = 0;
    obj->unk28 = 0;
    obj_src_lookup(obj);
    x = ((s16 *)obj)[3];
    bank = (x >> 12) & 0xf;
    index = x & 0xfff;
    find_or_alloc_obj_slots(0, bank << 12 | index, 0, 0, 0, &slot_mask, -1);
    obj->unk2C = (s32)gClassE9a0;
    obj->unk30 = (s32)parent;
    return (struct EffectChild *)obj;
}

/* Works out the effect's per-frame movement: each axis's change since the last frame (unk14/unk18 minus
 * the previous unk1C/unk20) goes to unk24/unk28, then the current position becomes the previous one. */
void obj_effect_child_method(struct EffectObj *obj)
{
    obj->unk24 = obj->unk14 - obj->unk1C;
    obj->unk28 = obj->unk18 - obj->unk20;
    obj->unk1C = obj->unk14;
    obj->unk20 = obj->unk18;
}

/* Moves the effect one frame: adds its per-frame velocity (unk24 for X, unk28 for Y) to its position,
 * and the extra Y term unk10 on top of the Y velocity. */
void obj_advance_pos(struct EffectObj *obj)
{
    obj->unk14 += obj->unk24;
    obj->unk18 += obj->unk28 + obj->unk10;
}

/* Sets the effect's position (unk14/unk18) and its previous position (unk1C/unk20) to the pair at src. */
void obj_set_pos_pair(struct EffectObj *obj, u32 *src)
{
    obj->unk14 = obj->unk1C = src[0];
    obj->unk18 = obj->unk20 = src[1];
}

/* Puts the effect's sprite on screen: its world position (unk14, unk18, 8.8 fixed point) minus the
 * camera position, in pixels. */
void obj_sprite_pos_rel_cam(struct EffectObj *obj, struct Vec2 *camera)
{
    obj->unk0C->x = (obj->unk14 - camera->x) >> 8;
    obj->unk0C->y = (obj->unk18 - camera->y) >> 8;
}

/* Reloads an effect object's sprite record if it isn't loaded yet, then either
 * refreshes the sprite (update != 0) or releases its slots (update == 0). */
void sprites_obj_refresh_sprite(struct EffectObj *obj, u32 update)
{
    struct Sprite *sprite = obj->unk0C;

    if (!sprite->gfx.bits.loaded)
    {
        obj_load_record(sprite, *(s8 *)&obj->unk08, -1, NULL, 0);
    }
    if (update != 0)
    {
        sprite_update_cd0(obj->unk0C);
    }
    else
    {
        obj_release_slots(obj->unk0C);
    }
}

/* Releases the child sprite made by obj_create_child (kept at +0x0C) and clears the pointer. */
void obj_release_child_131c(struct EffectObj *obj)
{
    release_obj_131c(obj->unk0C);
    obj->unk0C = NULL;
}

/* Creates obj's child sprite (bank 0, the sprite index is the halfword at +6, withSize is arg) and places it
 * at obj's position: x from +0x14 and y from +0x18, both 8.8 fixed point. The child is kept at +0x0C. */
void obj_create_child(struct EffectObj *obj, u32 arg)
{
    struct Sprite *child;

    child = create_obj_de4(0, *(s16 *)((u8 *)obj + 6), arg, -1, -1, -1, -1);
    obj->unk0C = child;
    child->x = obj->unk14 >> 8;
    obj->unk0C->y = obj->unk18 >> 8;
}

/* Placeholder method with nothing to report: always returns 0. */
s32 stub_return_zero_08162174(void)
{
    return 0;
}

/* Releases the object's child sprite, if it has one, and resets its class to gClassE9e8. When flags
 * bit 0 is set, also frees the object itself. */
void obj_release_both(struct EffectObj *obj, u32 flags)
{
    obj->unk2C = (s32)gClassE9e8;
    if (obj->unk0C != NULL)
    {
        obj_release_child_131c(obj);
    }
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Initialises an effect sub-object of class gClassE9e8 from its head template src: copies the
   head, sets the two 8.8 fixed-point coordinates from it, then loads the head's graphics and
   object slots. arg goes to obj->unk10. */
struct EffectObj *effect_sub_init_cls9e8(struct EffectObj *obj, struct EffectHead *src, s32 arg)
{
    s32 tmp;
    s32 x;
    s32 hi;
    u16 lo;

    obj->unk2C = (s32)gClassE9e8;
    obj->unk10 = arg;
    *(struct EffectHead *)obj = *src;
    obj->unk0C = NULL;
    obj->unk14 = obj->unk1C = ((s16 *)obj)[0] << 8;
    obj->unk18 = obj->unk20 = ((s16 *)obj)[1] << 8;
    obj->unk24 = 0;
    obj->unk28 = 0;
    lookup_or_alloc_13b4(0, ((s16 *)obj)[3], -1, 1);
    x = ((s16 *)obj)[3];
    hi = (x >> 12) & 0xf;
    lo = x & 0xfff;
    find_or_alloc_obj_slots(0, hi << 12 | lo, 0, 0, 0, &tmp, -1);
    return obj;
}

/* Steps the scene's effect task. State 0 sets the scene up: BG1's tilemap layer (tilesA, from
   gSceneBgGfxPack + 4 into screen block 23) and BG3's (tilesB, + 0x2F34 into block 29), their gfx,
   a child object (gravity 0x14) that lands on BG1's ground, the fade cleared (BLDCNT and BLDY
   shadows) and the DMA callback. State 1, every frame: runs the child's methods against the
   camera (scene->posX/posY, 24.8 fixed point) and scrolls BG1 and BG3 to it. */
s32 effect_step(struct EffectObj *effect, struct EffectWorld *scene)
{
    struct EffectChildSub
    {
        s16 ofs;
        u16 filler;
        void (*fn)(void *self);
    };

    u32 state = effect->unk00;
    struct EffectChildTable *table;
    struct EffectChildSub *method44;
    void *cam;
    s32 scrollX;
    s32 scrollY;

    switch (state)
    {
    case 0:
    {
        register const u8 *tilemap asm("r1");

        gEffectWorld = scene;
        scene->tilesA = obj_clear_tile_ptrs(heap_alloc2(0x824, 1, (const u8 *)gEffectTilesATag, 0));
        tilemap = gSceneBgGfxPack + 4;
        obj_setup_tiles(scene->tilesA, tilemap, 0xE0, 0x20, state, state, 0x0600B800, (u32 *)state);
        scene->tilesB = obj_clear_tile_ptrs(heap_alloc2(0x824, 1, (const u8 *)gEffectTilesBTag, 0));
        tilemap = gSceneBgGfxPack + 0x2F34;
        obj_setup_tiles(scene->tilesB, tilemap, 0xE0, 0x20, state, state, 0x0600E800, (u32 *)state);
    }
        init_bg_gfx(scene);
        scene->child = obj_init_ex(heap_alloc2(0x34, 1, (const u8 *)gEffectChildTag, 0), gEffectChildInit,
                                   scene->tilesA, 0x14);
        table = scene->child->table;
        table->fn1C((u8 *)scene->child + table->ofs18, 1);
        table = scene->child->table;
        table->fn2C((u8 *)scene->child + table->ofs28, 1);
        // BLDCNT and BLDY shadows: no fade
        REG_BUF_BLDCNT = state;
        REG_BUF_BLDY = state;
        set_irq_callback(2, effect_dma_callback);
        effect->unk00++;
        break;
    case 1:
        table = scene->child->table;
        table->fn14((u8 *)scene->child + table->ofs10, cam = &scene->posX);
        table = scene->child->table;
        table->fn3C((u8 *)scene->child + table->ofs38);
        method44 = (struct EffectChildSub *)((u8 *)scene->child->table + 0x40);
        method44->fn((u8 *)scene->child + method44->ofs);
        table = scene->child->table;
        table->fn34((u8 *)scene->child + table->ofs30, cam);
        scrollX = scene->posX >> 8;
        scrollY = scene->posY >> 8;
        obj_scroll_tile_ring(scene->tilesA, scrollX, scrollY);
        obj_scroll_tile_ring(scene->tilesB, scrollX, scrollY);
        // BG1HOFS/BG1VOFS, then BG3HOFS/BG3VOFS shadows
        REG_BUF_BG1HOFS = scrollX;
        REG_BUF_BG1VOFS = scrollY;
        REG_BUF_BG3HOFS = scrollX;
        REG_BUF_BG3VOFS = scrollY;
        break;
    }
    return 0;
}

/* Sets the object's class (unk04) to gClassEa60, then frees the object when flags bit 0 is set. */
void obj_set_class_ea60(struct EffectObj *obj, u32 flags)
{
    obj->unk04 = (u32)gClassEa60;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Clears the effect object's first word and sets its class to gEffectStateClass. Returns obj. */
struct EffectObj *obj_init_class_ea30(struct EffectObj *obj)
{
    obj->unk00 = 0;
    obj->unk04 = (u32)gEffectStateClass;
    return obj;
}

/* Empty placeholder callback: does nothing. */
void stub_nop_081623c4(void)
{
}

/* Sets the object's class (unk04) to gClassEa60, then frees the object when flags bit 0 is set. */
void obj_set_class_ea60_b(struct EffectObj *obj, u32 flags)
{
    obj->unk04 = (u32)gClassEa60;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Initialises an effect object: clears unk00 and sets its class (unk04) to the table
 * gUnknownEffectStateTable. */
void obj_init_class_ea48(struct EffectObj *obj)
{
    obj->unk00 = 0;
    obj->unk04 = (u32)gUnknownEffectStateTable;
}

/* Callback slot that reports "no" (0) and does nothing else. */
s32 stub_return_zero_081623f8(void)
{
    return 0;
}

/* Switches the effect to the gClassEa60 class; frees the effect when free_flag bit 0 is set. */
void obj_set_class_ea60_c(struct EffectObj *obj, u32 free_flag)
{
    obj->unk04 = (u32)gClassEa60;
    if (free_flag & 1)
    {
        heap_free_b(obj);
    }
}

/* Initializes a new effect: sets its class to gClassEa60 and clears unk00. */
void obj_init_class_ea60(struct EffectObj *obj)
{
    obj->unk04 = (u32)gClassEa60;
    obj->unk00 = 0;
}

/* IRQ callback for the effect scene: copies both BG tilemap layers (tilesA, tilesB) to VRAM by DMA. */
void effect_dma_callback(void)
{
    dma3_copy_tilemap(gEffectWorld->tilesA);
    dma3_copy_tilemap(gEffectWorld->tilesB);
}

/* Switches the effect to the gClassEa78 class: asks its child (if any) to
 * update, and frees the effect when flags bit 0 is set. */
void obj_set_class_ea78(struct EffectObj *obj, u32 flags)
{
    struct ChildObj *child;

    obj->unk04 = (u32)gClassEa78;
    child = (struct ChildObj *)obj->unk00;
    if (child != NULL)
    {
        child->vtable->slot8.fn((u8 *)child + child->vtable->slot8.offset, 3);
    }
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Initialises an effect object for the gClassEa78 class: sets the class and gives it an empty object list (unk00)
   from the list heap tag. Returns the object. */
void *init_cls_ea78(struct EffectObj *obj)
{
    obj->unk04 = (u32)gClassEa78;
    obj->unk00 = (u32)obj_list_init(heap_alloc2(0x10, 1, (const u8 *)gHeapTagListB, 0));
    return obj;
}

/* Empty callback: a slot in a handler table that does nothing (same as stub_nop_080514BE). */
void stub_nop_081624b0(void)
{
}

/* Sets the object's class to the root class gClassEa88 (the class of obj_set_class_ea88_keep too), then
 * frees the object when flags bit 0 (free) is set. */
void obj_set_class_ea88(struct BaseObj *obj, u32 flags)
{
    obj->vtable = gClassEa88;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Sets the object's class to the root class gClassEa88 and leaves the object alive (obj_set_class_ea88
 * without the free). */
void obj_set_class_ea88_keep(struct BaseObj *obj)
{
    obj->vtable = gClassEa88;
}

/* Sets up the bouncing drop effect in `p` (a 0x34-byte buffer): one sprite with the current
 * language's record (0x39 + language, or 0x3E), starting 40 px above the screen at x = 120 px,
 * falling onto y = 80 px. Returns the effect. */
struct DropBanner *effect_init_sprites(struct DropBanner *banner)
{
    struct Sprite *sprite;
    s32 i;

    banner->startX = 0x7800;
    banner->floorY = 0x5000;
    banner->unk24 = 0;
    banner->unk28 = 0;
    banner->timer = 300;
    banner->state = 0;
    i = 0;
    do
    {
        sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        banner->parts[i].sprite = sprite;
        switch (gSys.lang)
        {
        case 0:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x39, -1, NULL, 0);
            break;
        case 1:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x3A, -1, NULL, 0);
            break;
        case 2:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x3B, -1, NULL, 0);
            break;
        case 3:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x3C, -1, NULL, 0);
            break;
        case 4:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x3D, -1, NULL, 0);
            break;
        default:
            obj_load_record(sprite, i * 6 + 0x3E, -1, NULL, 0);
            break;
        }
        sprite_update_cd0(banner->parts[i].sprite);
        banner->parts[i].x = banner->startX;
        banner->parts[i].y = -0x2800;
        banner->parts[i].ofsX = 0;
        banner->parts[i].ofsY = 0;
        banner->parts[i].unkC = 0;
        banner->parts[i].speedY = 0;
        banner->parts[i].sprite->x = (banner->parts[i].x + banner->parts[i].ofsX) >> 8;
        banner->parts[i].sprite->y = (banner->parts[i].y + banner->parts[i].ofsY) >> 8;
        i++;
    } while (i <= 0);
    return banner;
}

/* Steps an effect: in state 0 it accelerates the y position, bounces it once when it passes 0x4FFF, and
 * writes the sprite position. In state 1 it counts down a timer (unk2C) and returns 1 when that runs out.
 * Returns 1 when the effect is finished. */
s32 effect_step_a(struct DropBanner *banner)
{
    s32 delta;
    register s32 pos asm("r1");
    switch (banner->state)
    {
    case 0:
        delta = banner->parts[0].speedY + 0x14;
        banner->parts[0].speedY = delta;
        pos = banner->parts[0].y + delta;
        banner->parts[0].y = pos;
        if (pos > 0x4FFF)
        {
            banner->parts[0].speedY = (-delta * 2) / 3;
            if ((banner->parts[0].speedY >> 8) == 0)
                goto finish;
        }
        banner->parts[0].sprite->x = (banner->parts[0].x + banner->parts[0].ofsX) >> 8;
        banner->parts[0].sprite->y = (banner->parts[0].y + banner->parts[0].ofsY) >> 8;
        break;
    case 1:
        if (--banner->timer <= 0)
            return 1;
        break;
    }
    return 0;
finish:
    banner->timer = 0x50;
    banner->state = 1;
    return 0;
}

/* Releases the child object in unk00; when flags has OBJ_FREE_SELF (bit 0) set, also frees this object. */
void obj_release_child_free(struct DropBanner *banner, u32 flags)
{
    release_obj_131c(banner->parts[0].sprite);
    if (flags & 1)
    {
        heap_free_b(banner);
    }
}

/* One step of the effect. State 1 drifts the sprite pair (posX up, posY down by 1000 in 8.8
 * fixed point each step) until its timer runs out, then state 2 holds it for 0x50 more steps.
 * Returns 1 once that hold is over, 0 otherwise. */
s32 effect_step_b(struct SpritePair *pair)
{
    switch (pair->state)
    {
    case 0:
        break;
    case 1:
        pair->timer--;
        if ((s16)pair->timer < 0)
        {
            pair->timer = 0x50;
            pair->state++;
        }
        pair->x[0] += 1000;
        pair->x[1] += -1000;
        pair->sprites[0]->x = (pair->x[0] >> 8) + pair->xOfs[0];
        pair->sprites[1]->x = (pair->x[1] >> 8) + pair->xOfs[1];
        break;
    case 2:
        pair->timer--;
        if ((s16)pair->timer > 0)
            return 0;
        return 1;
    }
    return 0;
}

/* Sets up the sliding sprite pair in `p` (a struct SpritePair): two sprites with the current
 * language's records (0x2E + language and 0x34 + language, or 0x2D and 0x33 for others) at y 80,
 * the first at the screen's left edge and the second at x 240, each nudged by a few pixels in
 * languages 1-4, sliding together for 30 frames. */
void effect_init_sprite_pair(struct SpritePair *pair)
{
    struct Sprite *sprite;
    s32 i;

    for (i = 0; i < 2; i++)
    {
        sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        pair->sprites[i] = sprite;
        switch (gSys.lang)
        {
        case 0:
            obj_load_record(pair->sprites[i], i * 6 + 0x2E, -1, NULL, 0);
            break;
        case 1:
            obj_load_record(pair->sprites[i], i * 6 + 0x2F, -1, NULL, 0);
            pair->xOfs[0] = -4;
            pair->xOfs[1] = 4;
            break;
        case 2:
            obj_load_record(pair->sprites[i], i * 6 + 0x30, -1, NULL, 0);
            pair->xOfs[0] = -4;
            pair->xOfs[1] = 4;
            break;
        case 3:
            obj_load_record(pair->sprites[i], i * 6 + 0x31, -1, NULL, 0);
            pair->xOfs[0] = -2;
            pair->xOfs[1] = 2;
            break;
        case 4:
            obj_load_record(pair->sprites[i], i * 6 + 0x32, -1, NULL, 0);
            pair->xOfs[0] = -2;
            pair->xOfs[1] = 2;
            break;
        default:
            obj_load_record(sprite, i * 6 + 0x2D, -1, NULL, 0);
            break;
        }
        sprite_update_cd0(pair->sprites[i]);
        pair->x[i] = (i * 15) << 12; /* 0 or 240 px */
        pair->sprites[i]->x = pair->x[i] >> 8;
        pair->sprites[i]->y = 80;
    }
    pair->timer = 30;
    pair->state = 1;
}

/* Releases the effect's two child objects (unk08 and unk0C) when they are set. With flags bit 0 the
 * effect itself is freed too. */
void obj_release_two_children(struct SpritePair *pair, u32 flags)
{
    if (pair->sprites[0] != NULL)
    {
        release_obj_131c(pair->sprites[0]);
    }
    if (pair->sprites[1] != NULL)
    {
        release_obj_131c(pair->sprites[1]);
    }
    if (flags & 1)
    {
        heap_free_b(pair);
    }
}

/* Clears a sliding sprite pair (struct SpritePair): both sprite pointers, both x positions,
 * both per-language x nudges, the timer and the state. Returns the object. */
struct SpritePair *obj_clear_bounds(struct SpritePair *pair)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        pair->sprites[i] = NULL;
        pair->x[i] = 0;
    }
    pair->timer = 0;
    pair->state = 0;
    pair->xOfs[0] = 0;
    pair->xOfs[1] = 0;
    return pair;
}

/* Sets up the zoom-in banner of a transition (stepped by effect_step_c): creates its sprite from
 * record 0x22-0x26 (one per language in gSys.lang, 0x21 otherwise) centred on screen at
 * (120, 80), and starts it at angle 0x100, state 0, timer 0. */
struct ZoomBanner *effect_create_sprites(struct ZoomBanner *banner)
{
    void *sprite;
    s32 y;

    sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
    banner->sprite = sprite;
    switch (gSys.lang) // language
    {
    case 0:
        obj_load_record(banner->sprite, 0x22, -1, NULL, 0);
        break;
    case 1:
        obj_load_record(banner->sprite, 0x23, -1, NULL, 0);
        break;
    case 2:
        obj_load_record(banner->sprite, 0x24, -1, NULL, 0);
        break;
    case 3:
        obj_load_record(banner->sprite, 0x25, -1, NULL, 0);
        break;
    case 4:
        obj_load_record(banner->sprite, 0x26, -1, NULL, 0);
        break;
    default:
        obj_load_record(sprite, 0x21, -1, NULL, 0);
        break;
    }
    sprite_update_cd0(banner->sprite);
    banner->sprite->x = 0x78;
    banner->sprite->y = y = 0x50;
    banner->timer = 0;
    banner->angle = y + 0xB0;
    banner->state = 0;
    return banner;
}

static inline void effect_c_wave(struct ZoomBanner *obj, s32 phase)
{
    obj->sprite->scaleX = (gSineTable[phase & 0xFF] / 64) * 2;
    obj->sprite->scaleY = (gSineTable[phase & 0xFF] / 64) * 2;
}

/* Steps the zoom-in banner set up by effect_create_sprites, once a frame. Its size (sprite +4/+6)
 * follows a sine wave of `angle` (8.8, 0x100 steps a cycle): it grows while the angle runs up to
 * 0x40 at 2 steps a frame, eases back a little up to 0x60 at 4 steps a frame, then holds for 80
 * frames. Returns 1 once it is done, 0 while it runs. */
u32 effect_step_c(struct ZoomBanner *banner)
{
    s32 phase = banner->angle >> 8;

    switch (banner->state)
    {
    case 0: /* grow */
        effect_c_wave(banner, phase);
        banner->angle += 0x200;
        if (phase > 0x40)
        {
            banner->state++;
        }
        break;
    case 1: /* ease back */
        effect_c_wave(banner, phase);
        banner->angle += 0x400;
        if (phase > 0x60)
        {
            banner->timer = 0x50;
            banner->state++;
        }
        break;
    case 2: /* hold */
        banner->timer -= 1;
        if (banner->timer > 0)
        {
            return 0;
        }
        return 1;
    }
    return 0;
}

/* Releases the object held in unk00 (its child), then frees the object itself when flags bit 0 is set. */
void obj_release_child_free_b(struct ZoomBanner *banner, u32 flags)
{
    release_obj_131c(banner->sprite);
    if (flags & 1)
    {
        heap_free_b(banner);
    }
}

/* Sets up a drop-in effect: rests at screen (120, 80) for 300 frames, and creates its sprite
 * (records 0x4A-0x4F, one per language in gSys.lang) at x 120, 40 pixels above the screen. */
struct DropBanner *effect_init_sprites_b(struct DropBanner *banner)
{
    struct Sprite *sprite;
    s32 i;

    banner->startX = 0x7800;
    banner->floorY = 0x5000;
    banner->unk24 = 0;
    banner->unk28 = 0;
    banner->timer = 300;
    banner->state = 0;
    i = 0;
    do
    {
        sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        banner->parts[i].sprite = sprite;
        switch (gSys.lang) // language
        {
        case 0:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x4B, -1, NULL, 0);
            break;
        case 1:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x4C, -1, NULL, 0);
            break;
        case 2:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x4D, -1, NULL, 0);
            break;
        case 3:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x4E, -1, NULL, 0);
            break;
        case 4:
            obj_load_record(banner->parts[i].sprite, i * 6 + 0x4F, -1, NULL, 0);
            break;
        default:
            obj_load_record(sprite, i * 6 + 0x4A, -1, NULL, 0);
            break;
        }
        sprite_update_cd0(banner->parts[i].sprite);
        banner->parts[i].x = banner->startX;
        banner->parts[i].y = -0x2800;
        banner->parts[i].ofsX = 0;
        banner->parts[i].ofsY = 0;
        banner->parts[i].unkC = 0;
        banner->parts[i].speedY = 0;
        banner->parts[i].sprite->x = (banner->parts[i].x + banner->parts[i].ofsX) >> 8;
        banner->parts[i].sprite->y = (banner->parts[i].y + banner->parts[i].ofsY) >> 8;
        i++;
    } while (i <= 0);
    return banner;
}

/* Falling effect. In state 0 gravity adds 0x14 to the vertical speed (unk10) each frame and moves the
   height (unk08). When the height passes the floor (0x4FFF) it bounces at -2/3 of its speed; once the
   bounce is under a pixel it stops and goes to state 1 with a wait of 0x50 frames. State 1 counts that
   wait down and returns 1 when it is over. The sprite's position is the height and x/y plus their offsets. */
s32 effect_step_d(struct DropBanner *banner)
{
    s32 vel;
    register s32 y asm("r1");
    switch (banner->state)
    {
    case 0:
        vel = banner->parts[0].speedY + 0x14;
        banner->parts[0].speedY = vel;
        y = banner->parts[0].y + vel;
        banner->parts[0].y = y;
        if (y > 0x4FFF)
        {
            banner->parts[0].speedY = (-vel * 2) / 3;
            if ((banner->parts[0].speedY >> 8) == 0)
                goto finish;
        }
        banner->parts[0].sprite->x = (banner->parts[0].x + banner->parts[0].ofsX) >> 8;
        banner->parts[0].sprite->y = (banner->parts[0].y + banner->parts[0].ofsY) >> 8;
        break;
    case 1:
        if (--banner->timer <= 0)
            return 1;
        break;
    }
    return 0;
finish:
    banner->timer = 0x50;
    banner->state = 1;
    return 0;
}

/* Releases the sprite whose pointer is the object's first word, then frees the object when free_flag bit 0
 * is set. */
void obj_release_child_free_c(struct DropBanner *banner, u32 flags)
{
    release_obj_131c(banner->parts[0].sprite);
    if (flags & 1)
    {
        heap_free_b(banner);
    }
}
