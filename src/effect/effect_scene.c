/* Effect scene: the scrolling tile ring with its ground lookups, the effect scene setup, and
 * the drop, banner and sliding-sprite effects. */

#include "global.h"
#include "struct/child_obj.h"
#include "struct/sprite_pos.h"
#include "struct/effect_obj.h"
#include "struct/tile_obj.h"
#include "struct/obj_vtable.h"
#include "struct/sys.h"
#include "struct/vt_slot.h"
#include "effect/effect_scene.h"
#include "system/agb_main.h"
#include "structs.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/sprite_nodes.h"

// TileRing.cursor: where the next tile goes in the 32x32 ring
struct RingCursor
{
    u8 col : 5;
    u8 row : 5;
    u8 rest : 6;
    u8 filler2[2];
};

struct TileRing
{
    u16 ring[0x400];
    struct RingCursor cursor;
    u16 *mapBuf;         /* the unpacked map (obj_setup_tiles) */
    u16 *srcMap;
    s32 unk80C;
    s32 unk810;
    s32 lastX;
    s32 lastY;
    u16 tileCol;
    u16 tileRow;
    u16 mapW;
    u16 mapH;
};

extern const u8 gTileBufferTag[];
extern void (*gUnk_03000C84)(const void *src, void *dst);
/* Sets up the tile ring for a packed map: unpacks the map into a heap buffer, allocates the per-column table, and fills the ring's 32x32 tiles from the map at the camera's tile position (x, y in pixels).
 * Takes the same arguments as obj_fill_tilemap32; unk80C goes unused, as the column table is allocated here. */
void obj_setup_tiles(struct TileRing *ring, const void *packedMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 unk810, s32 unk80C)
{
    struct RingCursor cursor;
    s32 row;
    s32 col;
    u16 **pMapBuf;
    s32 *pColTable;

    ring->srcMap = (u16 *)packedMap;
    pMapBuf = &ring->mapBuf;
    *pMapBuf = heap_alloc((s16)mapH * (s16)mapW * 2, 1, gTileBufferTag, 0);
    pColTable = &ring->unk80C;
    *pColTable = (s32)heap_alloc((s16)mapW * 4, 1, gTileBufferTag, 0);
    gUnk_03000C84(packedMap, ring->mapBuf);
    ring->srcMap = ring->mapBuf;
    ring->unk810 = unk810;
    ring->mapW = mapW;
    ring->mapH = mapH;
    ring->lastX = x;
    ring->lastY = y;
    ring->tileCol = x / 8;
    ring->tileRow = y / 8;
    ring->cursor.col = ring->tileCol;
    ring->cursor.row = ring->tileRow;
    obj_build_tile_table((struct TileObj *)ring);
    cursor = ring->cursor;
    for (row = 0; row < 32; row++)
    {
        for (col = 0; col < 32; col++)
        {
            ring->ring[cursor.row * 32 + cursor.col] = ring->srcMap[(ring->tileRow + row) * ring->mapW + (col + ring->tileCol)];
            cursor.col++;
        }
        cursor.row++;
    }
}

/* Fills the whole 32x32 tile ring from srcMap (mapW x mapH tiles, already unpacked) at the camera's
 * tile position (x, y in pixels), and sets the ring's position and cursor to match. obj_setup_tiles
 * does the same after unpacking. */
void obj_fill_tilemap32(struct TileRing *ring, u16 *srcMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 unk810, s32 unk80C)
{
    struct RingCursor cursor;
    s32 row;
    s32 col;

    ring->srcMap = srcMap;
    ring->unk810 = unk810;
    ring->unk80C = unk80C;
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
            ring->ring[cursor.row * 32 + cursor.col] = ring->srcMap[(ring->tileRow + row) * ring->mapW + (col + ring->tileCol)];
            cursor.col++;
        }
        cursor.row++;
    }
}

/* Scrolls the tile ring to the new camera position (x, y in pixels): each tile column or row that scrolls into view is copied from the source map into the ring, wrapping around the ring's 32x32 tiles, and the ring's cursor moves with it. */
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

extern struct Sys gSys;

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
    struct TileObj *tilesA;
    struct TileObj *tilesB;
    u8 filler34[0x3C - 0x34];
    struct EffectChild *child;
};

extern u32 gClassEa88[];
extern u32 gClassEa60[];
extern u32 gClassEa78[];
extern u32 gClassE9e8[];
extern s16 gSineTable[];

struct EffectC
{
    struct SpriteXY6 *sprite;
    s32 angle;
    s32 state;
    s32 timer;
};

struct SpriteXY6
{
    u8 filler0[4];
    s16 x;
    s16 y;
};
extern u32 gEffectStateClass[];
extern u32 gUnknownEffectStateTable[];
extern u32 gFrameUpdateClass[];
extern u32 gHeapTagListB[];
extern u32 gHeapTagOtkdB[];
extern u32 gHeapTagMt7p[];
extern u16 gUnk_02000050[];
extern u32 gClassE980[];
extern struct EffectWorld *gUnk_03001024;
void init_bg_gfx();
struct EffectChild *obj_init_ex(struct EffectObj *obj, void *src, void *parent, s32 extra);
void effect_dma_callback(void);
void cpu_fast_set(const void *src, void *dst, u32 ctl);
extern const u8 gUnk_08002D2C[];
extern const u16 gScenePaletteA[];
extern const u8 gBgDecompBufferTag[];
extern u8 gUnk_02000080[];
extern u8 gUnk_0200000A[];
extern u32 gClassE9a0[];

struct ChildVt4
{
    u8 filler0[4];
    struct ObjVtable *vtable;
};

struct PosPair
{
    s32 x;
    s32 y;
};

struct EffectHead
{
    u32 a;
    u32 b;
    u32 c;
};

struct EffectB
{
    u16 timer;
    s16 state;
    u16 ofsX;
    u16 ofsY;
    struct SpritePos *outX;
    struct SpritePos *outY;
    s32 posX;
    s32 posY;
};

void *obj_list_init(void *p);
s16 view_coord(struct TileObj *obj, s32 pos);
u32 arc_tan2(s32 x, s32 y);
u32 obj_classify_row(struct TileObj *obj, u32 index);
u32 classify_tile_code(void *obj, u32 tile, s32 row);
struct EffectObj *obj_init_class_ea30(struct EffectObj *obj);

static inline void *obj_src_lookup(struct EffectObj *obj)
{
    return lookup_or_alloc_13b4(0, ((s16 *)obj)[3], -1, 1);
}
void obj_setup_tiles(struct TileRing *ring, const void *packedMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 unk810, s32 unk80C);
void obj_scroll_tile_ring(struct TileRing *obj, u32 x, u32 y);
extern u32 gEffectTilesATag[];
extern u32 gEffectTilesBTag[];
extern u32 gEffectChildTag[];
extern u32 gEffectChildInit[];
extern u16 gUnk_02000014[];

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
u32 obj_classify_row(struct TileObj *obj, u32 col)
{
    struct RowClass result;
    s32 row;

    for (row = 0; row < TILEMAP_ROWS; row++)
    {
        u16 tile = obj->tiles808[obj->tileWidth * row + col];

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
 * surface entry (obj_build_tile_table, columns wrap at tileWidth) times 8, plus how far the
 * slope's top has dropped at x within the tile. */
s16 view_coord(struct TileObj *obj, s32 pos)
{
    s32 x = pos >> 8;
    u32 surface;

    surface = ((u32 *)obj->tiles80C)[(s16)(((u32)x >> 3) % obj->tileWidth)];
    switch (SURFACE_KIND(surface))
    {
    case SURFACE_SOLID:
        return SURFACE_ROW(surface) * 8;
    case SURFACE_SLOPE: /* 0 to 7 */
        {
            s32 top = SURFACE_ROW(surface) * 8;

            return (s16)(top + x % 8);
        }
    case SURFACE_SLOPE_FLIPPED: /* 8 to 1 */
        {
            s32 top = SURFACE_ROW(surface) * 8 + 8;

            return (s16)(top - x % 8);
        }
    case SURFACE_SLOPE2_B_FLIPPED: /* 8 to 5 */
        {
            s32 top = SURFACE_ROW(surface) * 8;
            s32 rise = x % 8 / 2 - 8;

            return (s16)(top - rise);
        }
    case SURFACE_SLOPE2_A_FLIPPED: /* 4 to 1 */
        {
            s32 top = SURFACE_ROW(surface) * 8 + 4;

            return (s16)(top - x % 8 / 2);
        }
    case SURFACE_SLOPE2_A: /* 0 to 3 */
        {
            s32 top = SURFACE_ROW(surface) * 8;

            return (s16)(top + x % 8 / 2);
        }
    case SURFACE_SLOPE2_B: /* 4 to 7 */
        {
            s32 top = SURFACE_ROW(surface) * 8;
            s32 drop = x % 8 / 2 + 4;

            return (s16)(top + drop);
        }
    }
    return SURFACE_ROW(surface) * 8;
}

/* Scans the tilemap column at x down from row y >> 3 for the first ground tile (inlined copy of
   scan_classify_rows_up). */
static inline u32 scan_rows_from(struct TileObj *obj, u32 x, u32 y)
{
    s32 row;
    u32 result;
    s16 col = (x >> 3) % obj->tileWidth;

    for (row = y >> 3; row < TILEMAP_ROWS; row++)
    {
        u32 tile = obj->tiles808[(obj->tileWidth * row) + (x >> 3)];

        result = classify_tile_code(obj, (u16)tile, row);
        if (SURFACE_ROW(result) != TILEMAP_ROWS)
            goto found;
    }
found:
    return result;
}

s16 scan_special_run(struct TileObj *obj, s32 xpos, s32 ypos)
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

            return (s16)(top + x % 8);
        }
    case SURFACE_SLOPE_FLIPPED: /* 8 to 1 */
        {
            s32 top = SURFACE_ROW(surface) * 8 + 8;

            return (s16)(top - x % 8);
        }
    case SURFACE_SLOPE2_B_FLIPPED: /* 8 to 5 */
        {
            s32 top = SURFACE_ROW(surface) * 8;
            s32 rise = x % 8 / 2 - 8;

            return (s16)(top - rise);
        }
    case SURFACE_SLOPE2_A_FLIPPED: /* 4 to 1 */
        {
            s32 top = SURFACE_ROW(surface) * 8 + 4;

            return (s16)(top - x % 8 / 2);
        }
    case SURFACE_SLOPE2_A: /* 0 to 3 */
        {
            s32 top = SURFACE_ROW(surface) * 8;

            return (s16)(top + x % 8 / 2);
        }
    case SURFACE_SLOPE2_B: /* 4 to 7 */
        {
            s32 top = SURFACE_ROW(surface) * 8;
            s32 drop = x % 8 / 2 + 4;

            return (s16)(top + drop);
        }
    }
    return SURFACE_ROW(surface) * 8;
}

/* Returns the slope step (0, +-0x10 or +-0x20) of the surface kind that the tile column at
   pos has in tiles80C (see enum SurfaceKind). */
s32 tile_step_by_mode(struct TileObj *obj, s32 pos)
{
    u32 entry;
    s32 kind;

    entry = ((u32 *)obj->tiles80C)[(s16)(((u32)(pos >> 8) >> 3) % obj->tileWidth)];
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
s32 view_angle(struct TileObj *obj, s32 x, s32 y)
{
    u16 rowX = view_coord(obj, x);
    s16 rowY = view_coord(obj, y);
    s32 dx = ((y - x) << 8) >> 16;
    s32 dy = rowY - (s16)rowX;

    return ((u32)arc_tan2(dx, (s16)dy) << 16) >> 24;
}

/* Fills the per-column surface table (tiles80C) with obj_classify_row's entry
 * for each tile column. */
void obj_build_tile_table(struct TileObj *obj)
{
    u32 *table;
    u32 *entry;
    s32 col;

    for (col = 0; col < obj->tileWidth; col++)
    {
        table = (u32 *)obj->tiles80C;
        entry = (u32 *)(col * 4 + (u32)table);
        *entry = obj_classify_row(obj, col);
    }
}

u32 scan_classify_rows_down(struct TileObj *obj, u32 x, u32 y)
{
    s32 row;
    u32 result;
    s16 col = (x >> 3) % obj->tileWidth;

    for (row = y >> 3; row > 0; row--)
    {
        u16 tile = obj->tiles808[obj->tileWidth * row + (x >> 3)];

        result = classify_tile_code(obj, tile & TILE_NUM_MASK, row);
        if ((s8)result != TILEMAP_ROWS)
            return result;
    }
    return result;
}

u32 scan_classify_rows_up(struct TileObj *obj, u32 x, u32 y)
{
  s32 row;
  u32 result;
  s16 col = (x >> 3) % obj->tileWidth;

  for (row = y >> 3; row < TILEMAP_ROWS; row++)
  {
    u16 tile = obj->tiles808[(obj->tileWidth * row) + (x >> 3)];
    result = classify_tile_code(obj, tile, row);
    if (SURFACE_ROW(result) != TILEMAP_ROWS)
    {
      return result;
    }
  }

  return result;
}

/* Returns the surface entry (tiles80C) of the tile column at x (8 units per tile column; columns wrap
   at tileWidth). */
u32 tile_col_entry(struct TileObj *obj, u32 x)
{
    return ((u32 *)obj->tiles80C)[(s16)((x >> 3) % obj->tileWidth)];
}

struct DmaChannel3
{
    vu32 sad;
    vu32 dad;
    vu32 cnt;
};

/* Copies the object's 0x800-byte tilemap to VRAM at unk810 with DMA3 (32-bit words, enabled).
 * Returns the DMA control register. */
u32 dma3_copy_tilemap(struct TileObj *obj)
{
    struct DmaChannel3 *dma = (struct DmaChannel3 *)REG_ADDR_DMA3SAD;

    dma->sad = (u32)obj;
    dma->dad = obj->unk810;
    dma->cnt = 0x84000200;
    return dma->cnt;
}

/* Frees the object's two tile buffers (tiles804 and the per-column surface table tiles80C), if
 * they are allocated, and clears their pointers. */
void obj_free_tile_bufs(struct TileObj *obj)
{
    if (obj->tiles804 != NULL)
    {
        heap_free_a(obj->tiles804);
        obj->tiles804 = NULL;
    }
    if (obj->tiles80C != NULL)
    {
        heap_free_a(obj->tiles80C);
        obj->tiles80C = NULL;
    }
}

/* Frees the tile buffers of obj, then obj itself when flags bit 0 is set. */
void obj_free_tiles(struct TileObj *obj, u32 flags)
{
    obj_free_tile_bufs(obj);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Forgets the object's two tile buffers (tiles804 and tiles80C) without freeing them; see obj_free_tile_bufs. */
struct TileObj *obj_clear_tile_ptrs(struct TileObj *obj)
{
    obj->tiles804 = NULL;
    obj->tiles80C = NULL;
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
    task_remove((struct ListNode *)obj, 3);
}

/* Per-frame task of a gClassE980 effect: Select (newly pressed) tears it down at once; otherwise it runs
 * its child's (unk20) update method with obj, and tears it down when that says it's done (nonzero). */
void obj_task_update(struct EffectObj *obj)
{
    struct Sys *sys = &gSys;
    struct ChildVt4 *child;
    struct ObjVtableB *vtable;

    // gSys + 0x2A: the keys newly pressed this frame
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

extern u32 gUnk_03000D48;
extern u32 gUnk_03000D4C;
extern u8 gUnk_0203FFB8[];
/* Per-frame object pass: updates the object list, sorts its sprite nodes, emits their OAM entries
 * and keeps the OAM write position (gSys + 0x880, SysBlock.oamCur880) for the next frame. */
void update_objects_frame(void)
{
    struct Sys *sys;
    u32 *oamCur;
    struct ListHeadX *list;
    u32 oam;

    sys = &gSys;
    oamCur = (u32 *)&sys->oamCur;
    oam = *oamCur;
    update_obj_list();
    obj_list_pass_0a8c();
    ((void (*)(u32, u32))gUnk_03000D48)(((struct ListHeadX *)gUnk_0203FFB8)->head3C,
        ((struct ListHeadX *)gUnk_0203FFB8)->head3C + 0xA14);
    list = (struct ListHeadX *)gUnk_0203FFB8;
    oam = ((u32 (*)(u32, u32))gUnk_03000D4C)(list->head3C, oam);
    *oamCur = oam;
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
    task_remove((struct ListNode *)obj, kind);
}

/* Constructor for an effect object: links it into the task list with gClassE980, allocates a 0x1C-byte
 * child linked both ways to it (class gFrameUpdateClass), gives it an 8-byte block at unk20, clears its
 * counters, and writes 0xDF and 0x1F to the two halfword registers at 0x02000050. */
struct EffectObj *effect_ctor_cls980(struct EffectObj *obj, u8 kind, void *data)
{
    struct EffectObj *child;

    task_insert((struct ListNode *)obj, kind, data);
    obj->unk18 = (s32)gClassE980;
    child = heap_alloc2(0x1c, 1, (const u8 *)gHeapTagOtkdB, 0);
    task_insert((struct ListNode *)child, 8, (u8 *)gHeapTagOtkdB);
    child->unk18 = (s32)gFrameUpdateClass;
    obj->unk1C = (s32)child;
    child->unk14 = (s32)obj;
    obj->unk20 = (s32)obj_init_class_ea30(heap_alloc2(8, 1, (const u8 *)gHeapTagMt7p, 0));
    obj->unk24 = 0;
    obj->unk28 = 0;
    obj->unk40 = 0;
    obj->unk44 = 0;
    {
        register vu16 *p asm("r1") = (vu16 *)gUnk_02000050;

        *p = 0xdf;
        p += 2;
        *p = 0x1f;
    }
    return obj;
}

/* Sets up the effect scene's backgrounds: decompresses the BG tiles (gUnk_08002D2C + 0x81F4) to
   VRAM char block 0, loads the BG palettes into the shadow (gUnk_02000080) with a new backdrop
   colour, points BG1 at screen block 23 and BG3 at block 29, turns both on in the DISPCNT shadow
   and marks BG palettes 0-14 dirty. gUnk_03000C84 is the RAM copy of the decompressor. */
void init_bg_gfx()
{
    const u8 *packed = gUnk_08002D2C + 0x81F4;
    u8 *tiles = heap_alloc(read_varlen_plus1((u8 *)packed), 1, gBgDecompBufferTag, 0);

    gUnk_03000C84(packed, tiles);
    cpu_fast_set(tiles, (void *)VRAM, 0x8000 / 4);
    if (tiles != NULL)
    {
        heap_free_a(tiles);
    }
    cpu_fast_set(gScenePaletteA, gUnk_02000080, 0x200 / 4);
    *(u16 *)gUnk_02000080 = 0x190; /* backdrop colour */
    {
        /* gUnk_0200000A: the BG1CNT shadow, followed by BG2CNT and BG3CNT */
        register vu16 *bgCnt asm("r1") = (vu16 *)gUnk_0200000A;

        *bgCnt = BGCNT_SCREENBASE(23) | BGCNT_PRIORITY(1);
        bgCnt += 2;
        *bgCnt = BGCNT_SCREENBASE(29) | BGCNT_PRIORITY(2);
    }
    *(vu16 *)0x02000000 |= DISPCNT_BG1_ON | DISPCNT_BG3_ON; /* DISPCNT shadow */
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

/* Adds a task of the given kind with its data to an effect object, sets the object's class word (unk18) to the frame-update class, and returns the object. */
void *obj_add_task(struct EffectObj *obj, u8 kind, void *data)
{
    task_insert((struct ListNode *)obj, kind, data);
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
    groundLimit = view_coord((struct TileObj *)obj->unk30, obj->unk14) << 8;
    if (obj->unk18 > groundLimit)
    {
        obj->unk18 = groundLimit;
    }
}

/* Empty callback: a slot in a handler table that does nothing (same as stub_nop_080514BE). */
void stub_nop_08161ff8(void)
{
}

/* Sets up an effect child from a template at src: copies its head, starts the position and velocity from the template's halfwords, looks up its source and claims its object slots (bank in the high 4 bits of the template's word 3, index in the low 12). The child keeps parent. */
struct EffectChild *obj_init_ex(struct EffectObj *obj, void *src, void *parent, s32 extra)
{
    s32 slot_mask;
    s32 x;
    s32 bank;
    u16 index;

    obj->unk2C = (s32)gClassE9e8;
    obj->unk10 = extra;
    *(struct EffectHead *)obj = *(struct EffectHead *)src;
    obj->unk0C = 0;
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
void obj_sprite_pos_rel_cam(struct EffectObj *obj, struct PosPair *camera)
{
    ((struct SpritePos *)obj->unk0C)->x = (obj->unk14 - camera->x) >> 8;
    ((struct SpritePos *)obj->unk0C)->y = (obj->unk18 - camera->y) >> 8;
}

/* Reloads an effect object's sprite record if it isn't loaded yet, then either
 * refreshes the sprite (update != 0) or releases its slots (update == 0). */
void sprites_obj_refresh_sprite(struct EffectObj *obj, u32 update)
{
    u8 *sprite = obj->unk0C;

    if (!(sprite[0x29] & 0x40))
    {
        obj_load_record((struct RecObj *)sprite, *(s8 *)&obj->unk08, -1, (void (*)(void *, s32))0, 0);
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
    struct SpritePos *child;

    child = (struct SpritePos *)create_obj_de4(0, *(s16 *)((u8 *)obj + 6), arg, -1, -1, -1, -1);
    obj->unk0C = child;
    child->x = obj->unk14 >> 8;
    ((struct SpritePos *)obj->unk0C)->y = obj->unk18 >> 8;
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
    obj->unk0C = 0;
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
   gUnk_08002D2C + 4 into screen block 23) and BG3's (tilesB, + 0x2F34 into block 29), their gfx,
   a child object (gravity 0x14) that lands on BG1's ground, the fade cleared (BLDCNT and BLDY
   shadows) and the DMA callback. State 1, every frame: runs the child's methods against the
   camera (scene->posX/posY, 24.8 fixed point) and scrolls BG1 and BG3 to it. */
s32 effect_step(struct EffectObj *effect, struct EffectWorld *scene)
{
    struct EffectChildSub { s16 ofs; u16 filler; void (*fn)(void *self); };
    u32 state = effect->unk00;
    struct EffectChildTable *table;
    struct EffectChildSub *method44;
    vu16 *reg;
    void *cam;
    s32 scrollX;
    s32 scrollY;

    switch (state)
    {
    case 0:
        {
            register const u8 *tilemap asm("r1");

            gUnk_03001024 = scene;
            scene->tilesA = obj_clear_tile_ptrs(heap_alloc2(0x824, 1, (const u8 *)gEffectTilesATag, 0));
            tilemap = gUnk_08002D2C + 4;
            obj_setup_tiles((struct TileRing *)scene->tilesA, tilemap, 0xE0, 0x20, state, state, 0x0600B800, state);
            scene->tilesB = obj_clear_tile_ptrs(heap_alloc2(0x824, 1, (const u8 *)gEffectTilesBTag, 0));
            tilemap = gUnk_08002D2C + 0x2F34;
            obj_setup_tiles((struct TileRing *)scene->tilesB, tilemap, 0xE0, 0x20, state, state, 0x0600E800, state);
        }
        init_bg_gfx(scene);
        scene->child = obj_init_ex(heap_alloc2(0x34, 1, (const u8 *)gEffectChildTag, 0), gEffectChildInit, scene->tilesA, 0x14);
        table = scene->child->table;
        table->fn1C((u8 *)scene->child + table->ofs18, 1);
        table = scene->child->table;
        table->fn2C((u8 *)scene->child + table->ofs28, 1);
        // BLDCNT and BLDY shadows: no fade
        reg = gUnk_02000050;
        *reg = state;
        reg += 2;
        *reg = state;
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
        obj_scroll_tile_ring((struct TileRing *)scene->tilesA, scrollX, scrollY);
        obj_scroll_tile_ring((struct TileRing *)scene->tilesB, scrollX, scrollY);
        // BG1HOFS/BG1VOFS, then BG3HOFS/BG3VOFS shadows
        reg = gUnk_02000014;
        *reg = scrollX;
        reg++;
        *reg = scrollY;
        reg += 3;
        *reg = scrollX;
        reg++;
        *reg = scrollY;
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

/* Initialises an effect object: clears unk00 and sets its class (unk04) to the table gUnknownEffectStateTable. */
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
    dma3_copy_tilemap(gUnk_03001024->tilesA);
    dma3_copy_tilemap(gUnk_03001024->tilesB);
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

/* Sets the effect object's class to gClassEa88 (the class of obj_set_class_ea88_keep too), then
 * frees the object when flags bit 0 (free) is set. */
void obj_set_class_ea88(struct EffectObj *obj, u32 flags)
{
    obj->unk00 = (u32)gClassEa88;
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Sets the effect object's class to gClassEa88 and leaves the object alive (obj_set_class_ea88 without the free). */
void obj_set_class_ea88_keep(struct EffectObj *obj)
{
    obj->unk00 = (u32)gClassEa88;
}

struct SpriteEntry
{
    void *sprite;
    s32 x;
    s32 y;
    s32 unkC;
    s32 unk10;
    s32 vx;
    s32 vy;
};

/* A language-specific sprite that drops in from above the screen, bounces and rests
 * (the same layout as struct EffectObj, which effect_step_a steps). */
struct DropInEffect
{
    struct SpriteEntry entries[1]; /* 0x00 */
    s32 restX;                     /* 0x1C */
    s32 restY;                     /* 0x20 */
    s32 unk24;
    s32 unk28;
    s32 timer;                     /* 0x2C */
    s32 state;                     /* 0x30 */
};

/* A sprite dropped from above the screen that bounces on the floor (0x34 bytes, made by
 * effect_init_sprites, moved by effect_step_a). Same layout as SpriteEntries, whose
 * entries[1] really holds the fields from startX on. */
struct DropEffect
{
    struct SpriteEntry sprites[1]; /* unk10: fall speed; vx/vy: offset added on screen */
    s32 startX;                    /* 1/256 px */
    s32 floorY;                    /* 1/256 px */
    s32 unk24;
    s32 unk28;
    s32 timer;                     /* frames to wait after the last bounce */
    s32 phase;                     /* 0: falling, 1: waiting */
};

/* Sets up the bouncing drop effect in `p` (a 0x34-byte buffer): one sprite with the current
 * language's record (0x39 + language, or 0x3E), starting 40 px above the screen at x = 120 px,
 * falling onto y = 80 px. Returns the effect. */
s32 effect_init_sprites(void *p)
{
    struct DropEffect *effect = p;
    void *sprite;
    s32 i;

    effect->startX = 0x7800;
    effect->floorY = 0x5000;
    effect->unk24 = 0;
    effect->unk28 = 0;
    effect->timer = 300;
    effect->phase = 0;
    i = 0;
    do
    {
        sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        effect->sprites[i].sprite = sprite;
        switch (gSys.lang)
        {
        case 0:
            obj_load_record(effect->sprites[i].sprite, i * 6 + 0x39, -1, 0, 0);
            break;
        case 1:
            obj_load_record(effect->sprites[i].sprite, i * 6 + 0x3A, -1, 0, 0);
            break;
        case 2:
            obj_load_record(effect->sprites[i].sprite, i * 6 + 0x3B, -1, 0, 0);
            break;
        case 3:
            obj_load_record(effect->sprites[i].sprite, i * 6 + 0x3C, -1, 0, 0);
            break;
        case 4:
            obj_load_record(effect->sprites[i].sprite, i * 6 + 0x3D, -1, 0, 0);
            break;
        default:
            obj_load_record(sprite, i * 6 + 0x3E, -1, 0, 0);
            break;
        }
        sprite_update_cd0(effect->sprites[i].sprite);
        effect->sprites[i].x = effect->startX;
        effect->sprites[i].y = -0x2800;
        effect->sprites[i].vx = 0;
        effect->sprites[i].vy = 0;
        effect->sprites[i].unkC = 0;
        effect->sprites[i].unk10 = 0;
        ((struct SpritePos *)effect->sprites[i].sprite)->x = (effect->sprites[i].x + effect->sprites[i].vx) >> 8;
        ((struct SpritePos *)effect->sprites[i].sprite)->y = (effect->sprites[i].y + effect->sprites[i].vy) >> 8;
        i++;
    } while (i <= 0);
    return (s32)effect;
}

/* Steps an effect: in state 0 it accelerates the y position, bounces it once when it passes 0x4FFF, and writes the sprite position. In state 1 it counts down a timer (unk2C) and returns 1 when that runs out. Returns 1 when the effect is finished. */
s32 effect_step_a(struct EffectObj *effect)
{
    s32 delta;
    register s32 pos asm("r1");
    switch (effect->unk30)
    {
    case 0:
        delta = effect->unk10 + 0x14;
        effect->unk10 = delta;
        pos = effect->unk08 + delta;
        effect->unk08 = pos;
        if (pos > 0x4FFF)
        {
            effect->unk10 = (-delta * 2) / 3;
            if ((effect->unk10 >> 8) == 0)
                goto finish;
        }
        ((struct SpritePos *)effect->unk00)->x = (effect->unk04 + effect->unk14) >> 8;
        ((struct SpritePos *)effect->unk00)->y = (effect->unk08 + effect->unk18) >> 8;
        break;
    case 1:
        if (--effect->unk2C <= 0)
            return 1;
        break;
    }
    return 0;
finish:
    effect->unk2C = 0x50;
    effect->unk30 = 1;
    return 0;
}

/* Releases the child object in unk00; when flags has OBJ_FREE_SELF (bit 0) set, also frees this object. */
void obj_release_child_free(struct EffectObj *obj, u32 flags)
{
    release_obj_131c((void *)obj->unk00);
    if (flags & OBJ_FREE_SELF)
    {
        heap_free_b(obj);
    }
}

/* One step of the effect. State 1 drifts the sprite pair (posX up, posY down by 1000 in 8.8
 * fixed point each step) until its timer runs out, then state 2 holds it for 0x50 more steps.
 * Returns 1 once that hold is over, 0 otherwise. */
s32 effect_step_b(struct EffectB *obj)
{
    switch (obj->state)
    {
    case 0:
        break;
    case 1:
        obj->timer--;
        if ((s16)obj->timer < 0)
        {
            obj->timer = 0x50;
            obj->state++;
        }
        obj->posX += 1000;
        obj->posY += -1000;
        obj->outX->x = (obj->posX >> 8) + obj->ofsX;
        obj->outY->x = (obj->posY >> 8) + obj->ofsY;
        break;
    case 2:
        obj->timer--;
        if ((s16)obj->timer > 0)
            return 0;
        return 1;
    }
    return 0;
}

/* Two sprites that start at the screen's left and right edges and slide together (0x18 bytes,
 * cleared by obj_clear_bounds, set up by effect_init_sprite_pair, moved by effect_step_b, which
 * sees the same object as a struct EffectB). */
struct SpritePair
{
    u16 timer;       /* frames left to slide */
    s16 state;       /* 1: sliding, 2: holding */
    u16 xOfs[2];     /* per-language x nudge added to each sprite on screen, px */
    void *sprites[2];
    s32 x[2];        /* 1/256 px */
};

/* Sets up the sliding sprite pair in `p` (a struct SpritePair): two sprites with the current
 * language's records (0x2E + language and 0x34 + language, or 0x2D and 0x33 for others) at y 80,
 * the first at the screen's left edge and the second at x 240, each nudged by a few pixels in
 * languages 1-4, sliding together for 30 frames. */
void effect_init_sprite_pair(void *p)
{
    struct SpritePair *pair = p;
    void *sprite;
    s32 i;

    for (i = 0; i < 2; i++)
    {
        sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        pair->sprites[i] = sprite;
        switch (gSys.lang)
        {
        case 0:
            obj_load_record(pair->sprites[i], i * 6 + 0x2E, -1, 0, 0);
            break;
        case 1:
            obj_load_record(pair->sprites[i], i * 6 + 0x2F, -1, 0, 0);
            pair->xOfs[0] = -4;
            pair->xOfs[1] = 4;
            break;
        case 2:
            obj_load_record(pair->sprites[i], i * 6 + 0x30, -1, 0, 0);
            pair->xOfs[0] = -4;
            pair->xOfs[1] = 4;
            break;
        case 3:
            obj_load_record(pair->sprites[i], i * 6 + 0x31, -1, 0, 0);
            pair->xOfs[0] = -2;
            pair->xOfs[1] = 2;
            break;
        case 4:
            obj_load_record(pair->sprites[i], i * 6 + 0x32, -1, 0, 0);
            pair->xOfs[0] = -2;
            pair->xOfs[1] = 2;
            break;
        default:
            obj_load_record(sprite, i * 6 + 0x2D, -1, 0, 0);
            break;
        }
        sprite_update_cd0(pair->sprites[i]);
        pair->x[i] = (i * 15) << 12; /* 0 or 240 px */
        ((struct SpritePos *)pair->sprites[i])->x = pair->x[i] >> 8;
        ((struct SpritePos *)pair->sprites[i])->y = 80;
    }
    pair->timer = 30;
    pair->state = 1;
}

/* Releases the effect's two child objects (unk08 and unk0C) when they are set. With flags bit 0 the
 * effect itself is freed too. */
void obj_release_two_children(struct EffectObj *obj, u32 flags)
{
    if (obj->unk08 != 0)
    {
        release_obj_131c((void *)obj->unk08);
    }
    if (obj->unk0C != NULL)
    {
        release_obj_131c(obj->unk0C);
    }
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Clears a sliding sprite pair (struct SpritePair): both sprite pointers, both x positions,
 * both per-language x nudges, the timer and the state. Returns the object. */
struct EffectB *obj_clear_bounds(struct EffectB *obj)
{
    struct SpritePair *p = (struct SpritePair *)obj;
    s32 i;

    for (i = 0; i < 2; i++)
    {
        p->sprites[i] = 0;
        p->x[i] = 0;
    }
    p->timer = 0;
    p->state = 0;
    p->xOfs[0] = 0;
    p->xOfs[1] = 0;
    return obj;
}

/* Sets up the zoom-in banner of a transition (stepped by effect_step_c): creates its sprite from
 * record 0x22-0x26 (one per language in gSys[0x8C0], 0x21 otherwise) centred on screen at
 * (120, 80), and starts it at angle 0x100, state 0, timer 0. */
struct EffectC *effect_create_sprites(struct EffectC *banner)
{
    void *sprite;
    s32 y;

    sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
    banner->sprite = sprite;
    switch (gSys.lang) // language
    {
    case 0:
        obj_load_record((struct RecObj *)banner->sprite, 0x22, -1, (void (*)(void *, s32))0, 0);
        break;
    case 1:
        obj_load_record((struct RecObj *)banner->sprite, 0x23, -1, (void (*)(void *, s32))0, 0);
        break;
    case 2:
        obj_load_record((struct RecObj *)banner->sprite, 0x24, -1, (void (*)(void *, s32))0, 0);
        break;
    case 3:
        obj_load_record((struct RecObj *)banner->sprite, 0x25, -1, (void (*)(void *, s32))0, 0);
        break;
    case 4:
        obj_load_record((struct RecObj *)banner->sprite, 0x26, -1, (void (*)(void *, s32))0, 0);
        break;
    default:
        obj_load_record(sprite, 0x21, -1, 0, 0);
        break;
    }
    sprite_update_cd0((struct ObjNode *)banner->sprite);
    ((struct SpritePos *)banner->sprite)->x = 0x78;
    ((struct SpritePos *)banner->sprite)->y = y = 0x50;
    banner->timer = 0;
    banner->angle = y + 0xB0;
    banner->state = 0;
    return banner;
}

static inline void effect_c_wave(struct EffectC *obj, s32 phase)
{
    obj->sprite->x = (gSineTable[phase & 0xFF] / 64) * 2;
    obj->sprite->y = (gSineTable[phase & 0xFF] / 64) * 2;
}

/* Steps the zoom-in banner set up by effect_create_sprites, once a frame. Its size (sprite +4/+6)
 * follows a sine wave of `angle` (8.8, 0x100 steps a cycle): it grows while the angle runs up to
 * 0x40 at 2 steps a frame, eases back a little up to 0x60 at 4 steps a frame, then holds for 80
 * frames. Returns 1 once it is done, 0 while it runs. */
u32 effect_step_c(struct EffectC *banner)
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
void obj_release_child_free_b(struct EffectObj *obj, u32 flags)
{
    release_obj_131c((void *)obj->unk00);
    if (flags & 1)
    {
        heap_free_b(obj);
    }
}

/* Sets up a drop-in effect: rests at screen (120, 80) for 300 frames, and creates its sprite
 * (records 0x4A-0x4F, one per language in gSys[0x8C0]) at x 120, 40 pixels above the screen. */
s32 effect_init_sprites_b(void *p)
{
    struct DropInEffect *obj = p;
    void *sprite;
    s32 i;

    obj->restX = 0x7800;
    obj->restY = 0x5000;
    obj->unk24 = 0;
    obj->unk28 = 0;
    obj->timer = 300;
    obj->state = 0;
    i = 0;
    do
    {
        sprite = create_obj_de4(4, 0x5005, 1, -1, -1, -1, -1);
        obj->entries[i].sprite = sprite;
        switch (gSys.lang) // language
        {
        case 0:
            obj_load_record(obj->entries[i].sprite, i * 6 + 0x4B, -1, 0, 0);
            break;
        case 1:
            obj_load_record(obj->entries[i].sprite, i * 6 + 0x4C, -1, 0, 0);
            break;
        case 2:
            obj_load_record(obj->entries[i].sprite, i * 6 + 0x4D, -1, 0, 0);
            break;
        case 3:
            obj_load_record(obj->entries[i].sprite, i * 6 + 0x4E, -1, 0, 0);
            break;
        case 4:
            obj_load_record(obj->entries[i].sprite, i * 6 + 0x4F, -1, 0, 0);
            break;
        default:
            obj_load_record(sprite, i * 6 + 0x4A, -1, 0, 0);
            break;
        }
        sprite_update_cd0(obj->entries[i].sprite);
        obj->entries[i].x = obj->restX;
        obj->entries[i].y = -0x2800;
        obj->entries[i].vx = 0;
        obj->entries[i].vy = 0;
        obj->entries[i].unkC = 0;
        obj->entries[i].unk10 = 0;
        ((struct SpritePos *)obj->entries[i].sprite)->x = (obj->entries[i].x + obj->entries[i].vx) >> 8;
        ((struct SpritePos *)obj->entries[i].sprite)->y = (obj->entries[i].y + obj->entries[i].vy) >> 8;
        i++;
    } while (i <= 0);
    return (s32)obj;
}


/* Falling effect. In state 0 gravity adds 0x14 to the vertical speed (unk10) each frame and moves the
   height (unk08). When the height passes the floor (0x4FFF) it bounces at -2/3 of its speed; once the
   bounce is under a pixel it stops and goes to state 1 with a wait of 0x50 frames. State 1 counts that
   wait down and returns 1 when it is over. The sprite's position is the height and x/y plus their offsets. */
s32 effect_step_d(struct EffectObj *obj)
{
    s32 vel;
    register s32 y asm("r1");
    switch (obj->unk30)
    {
    case 0:
        vel = obj->unk10 + 0x14;
        obj->unk10 = vel;
        y = obj->unk08 + vel;
        obj->unk08 = y;
        if (y > 0x4FFF)
        {
            obj->unk10 = (-vel * 2) / 3;
            if ((obj->unk10 >> 8) == 0)
                goto finish;
        }
        ((struct SpritePos *)obj->unk00)->x = (obj->unk04 + obj->unk14) >> 8;
        ((struct SpritePos *)obj->unk00)->y = (obj->unk08 + obj->unk18) >> 8;
        break;
    case 1:
        if (--obj->unk2C <= 0)
            return 1;
        break;
    }
    return 0;
finish:
    obj->unk2C = 0x50;
    obj->unk30 = 1;
    return 0;
}

/* Releases the sprite whose pointer is the object's first word, then frees the object when free_flag bit 0 is set. */
void obj_release_child_free_c(void *obj, u32 free_flag)
{
    release_obj_131c(*(void **)obj);
    if (free_flag & 1)
    {
        heap_free_b(obj);
    }
}
