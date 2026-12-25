/* A background larger than its tile map (struct TileRing): scrolling it in, and where the ground is. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "minigame/tile_ring.h"
#include "struct/tile_ring.h"
#include "system/heap.h"

#define TILEMAP_ROWS  32
#define TILE_NUM_MASK 0x3FF /* BG tilemap entry: tile number */
#define TILE_HFLIP    0x400 /* BG tilemap entry: horizontal flip */

extern const u8 gHeapTagTileRing[];

/* Fills the whole ring with the map tiles from tileCol, tileRow on (cursor, row and col are scratch
 * variables) */
#define FILL_TILE_RING(ring_, cursor, row, col)                                                       \
    cursor = (ring_)->cursor;                                                                         \
    for (row = 0; row < 32; row++)                                                                    \
    {                                                                                                 \
        for (col = 0; col < 32; col++)                                                                \
        {                                                                                             \
            (ring_)->ring[cursor.row * 32 + cursor.col] =                                             \
                (ring_)->srcMap[((ring_)->tileRow + row) * (ring_)->mapW + (col + (ring_)->tileCol)]; \
            cursor.col++;                                                                             \
        }                                                                                             \
                                                                                                      \
        cursor.row++;                                                                                 \
    }

/* Sets up a tile ring for a packed map: unpacks the map into a heap buffer, looks up the ground of its
 * columns and fills the ring from the camera position (x, y in pixels) on. surfaces is not used, as that
 * table is made here. */
void tile_ring_init_packed(struct TileRing *ring, const void *packedMap, s16 mapW, s16 mapH, s32 x, s32 y,
                           s32 vramDest, struct Surface *surfaces)
{
    struct RingCursor cursor;
    s32 row;
    s32 col;

    ring->srcMap = (u16 *)packedMap;
    ring->mapBuf = NEW(heap_new_array(mapH * mapW * sizeof(u16), 1, gHeapTagTileRing, 0));
    ring->surfaces = NEW(heap_new_array(mapW * sizeof(struct Surface), 1, gHeapTagTileRing, 0));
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

    tile_ring_scan_surfaces(ring);
    FILL_TILE_RING(ring, cursor, row, col);
}

/* Sets up a tile ring for a map that is unpacked already, with the caller's table of its columns' ground. */
void tile_ring_init(struct TileRing *ring, u16 *srcMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 vramDest,
                    struct Surface *surfaces)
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
    FILL_TILE_RING(ring, cursor, row, col);
}

/* Copies map column srcCol, from row srcRow on, into the ring's column at the cursor (i is a loop
 * variable) */
#define COPY_MAP_COLUMN(ring_, cursor, srcCol, srcRow)                      \
    for (i = 0; i < 32; i++)                                                \
    {                                                                       \
        (ring_)->ring[(cursor).row * 32 + (cursor).col] =                   \
            (ring_)->srcMap[(s16)(srcRow) * (ring_)->mapW + (s16)(srcCol)]; \
        (cursor).row++;                                                     \
        (srcRow) = ((s16)(srcRow) + 1) % (ring_)->mapH;                     \
    }

/* The same for map row srcRow, from column srcCol on */
#define COPY_MAP_ROW(ring_, cursor, srcCol, srcRow)                         \
    for (i = 0; i < 32; i++)                                                \
    {                                                                       \
        (ring_)->ring[(cursor).row * 32 + (cursor).col] =                   \
            (ring_)->srcMap[(s16)(srcRow) * (ring_)->mapW + (s16)(srcCol)]; \
        (cursor).col++;                                                     \
        (srcCol) = ((s16)(srcCol) + 1) % (ring_)->mapW;                     \
    }

/* Moves the ring to a new camera position (x, y in pixels): each map column or row that comes into view
 * is copied into the ring in place of the one that left it. */
void tile_ring_scroll(struct TileRing *ring, u32 x, u32 y)
{
    struct RingCursor cursor;
    s32 i;

    if (x > ring->lastX)
    {
        while ((x >> 3) != ring->tileCol)
        {
            u16 srcCol = (ring->tileCol + 32) % ring->mapW;
            u16 srcRow = ring->tileRow % ring->mapH;

            cursor = ring->cursor;
            cursor.col += 32;
            COPY_MAP_COLUMN(ring, cursor, srcCol, srcRow);
            ring->cursor.col++;
            ring->tileCol++;
        }
    }
    else if (x < ring->lastX)
    {
        while ((x >> 3) != ring->tileCol)
        {
            u16 srcCol = (ring->tileCol - 1) % ring->mapW;
            u16 srcRow = ring->tileRow % ring->mapH;

            cursor = ring->cursor;
            cursor.col--;
            COPY_MAP_COLUMN(ring, cursor, srcCol, srcRow);
            ring->cursor.col--;
            ring->tileCol--;
        }
    }

    if (y > ring->lastY)
    {
        while ((y >> 3) != ring->tileRow)
        {
            u16 srcCol = ring->tileCol % ring->mapW;
            u16 srcRow = (ring->tileRow + 32) % ring->mapH;

            cursor = ring->cursor;
            cursor.row += 32;
            COPY_MAP_ROW(ring, cursor, srcCol, srcRow);
            ring->cursor.row++;
            ring->tileRow++;
        }
    }
    else if (y < ring->lastY)
    {
        while ((y >> 3) != ring->tileRow)
        {
            u16 srcCol = ring->tileCol % ring->mapW;
            u16 srcRow = (ring->tileRow - 1) % ring->mapH;

            cursor = ring->cursor;
            cursor.row--;
            COPY_MAP_ROW(ring, cursor, srcCol, srcRow);
            ring->cursor.row--;
            ring->tileRow--;
        }
    }

    ring->lastX = x;
    ring->lastY = y;
    ring->tileCol = ring->lastX / 8;
    ring->tileRow = ring->lastY / 8;
}

static inline s32 surface_row(const struct Surface *surface)
{
    return surface->row;
}

static inline s32 surface_kind(const struct Surface *surface)
{
    return surface->kind;
}

static inline void surface_set_row(struct Surface *surface, s32 row)
{
    surface->row = row;
}

/* The surface of a tile in map row `row`: solid or a slope, which its horizontal flip mirrors. A tile
 * that is no ground gives row TILEMAP_ROWS. Knows fewer ground tiles than tile_ring_scan_column. */
struct Surface tile_ring_tile_surface(void *unused, u16 tile, s32 row)
{
    struct Surface result;

    switch (tile & TILE_NUM_MASK)
    {
    case 0xA5 ... 0xA6:
    case 0xC0 ... 0xC4:
        result.kind = SURFACE_SOLID;
        surface_set_row(&result, row);
        return result;

    case 0xCF:
    case 0xF0:
        if (tile & TILE_HFLIP)
            result.kind = SURFACE_SLOPE_FLIPPED;
        else
            result.kind = SURFACE_SLOPE;

        surface_set_row(&result, row);
        return result;

    case 0xF1:
        if (tile & TILE_HFLIP)
            result.kind = SURFACE_SLOPE2_A_FLIPPED;
        else
            result.kind = SURFACE_SLOPE2_A;

        surface_set_row(&result, row);
        return result;

    case 0xF2:
        if (tile & TILE_HFLIP)
            result.kind = SURFACE_SLOPE2_B_FLIPPED;
        else
            result.kind = SURFACE_SLOPE2_B;

        surface_set_row(&result, row);
        return result;
    }

    result.kind = SURFACE_SOLID;
    surface_set_row(&result, TILEMAP_ROWS);
    return result;
}

/* The surface of the topmost ground tile in map column col, or row TILEMAP_ROWS when there is none. */
struct Surface tile_ring_scan_column(struct TileRing *ring, u32 col)
{
    struct Surface result;
    s32 row;

    for (row = 0; row < TILEMAP_ROWS; row++)
    {
        u16 tile = ring->srcMap[ring->mapW * row + col];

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
            surface_set_row(&result, row);
            return result;

        case 0xCF:
        case 0xF0:
        case 0x1EF:
        case 0x210:
            if (tile & TILE_HFLIP)
                result.kind = SURFACE_SLOPE_FLIPPED;
            else
                result.kind = SURFACE_SLOPE;

            surface_set_row(&result, row);
            return result;

        case 0xF1:
        case 0x1A6:
            if (tile & TILE_HFLIP)
                result.kind = SURFACE_SLOPE2_A_FLIPPED;
            else
                result.kind = SURFACE_SLOPE2_A;

            surface_set_row(&result, row);
            return result;

        case 0xF2:
        case 0x1A7:
            if (tile & TILE_HFLIP)
                result.kind = SURFACE_SLOPE2_B_FLIPPED;
            else
                result.kind = SURFACE_SLOPE2_B;

            surface_set_row(&result, row);
            return result;
        }
    }

    result.kind = SURFACE_SOLID;
    surface_set_row(&result, TILEMAP_ROWS);
    return result;
}

/* Returns the y in pixels of the surface's top at x within its tile */
#define RETURN_SURFACE_TOP_Y(surface, x)           \
    switch (surface_kind(&(surface)))              \
    {                                              \
    case SURFACE_SOLID:                            \
        return surface_row(&(surface)) * 8;        \
                                                   \
    case SURFACE_SLOPE: /* 0 to 7 */               \
    {                                              \
        s32 top = surface_row(&(surface)) * 8;     \
                                                   \
        return top + (x) % 8;                      \
    }                                              \
                                                   \
    case SURFACE_SLOPE_FLIPPED: /* 8 to 1 */       \
    {                                              \
        s32 top = surface_row(&(surface)) * 8 + 8; \
                                                   \
        return top - (x) % 8;                      \
    }                                              \
                                                   \
    case SURFACE_SLOPE2_B_FLIPPED: /* 8 to 5 */    \
    {                                              \
        s32 top = surface_row(&(surface)) * 8;     \
        s32 rise = (x) % 8 / 2 - 8;                \
                                                   \
        return top - rise;                         \
    }                                              \
                                                   \
    case SURFACE_SLOPE2_A_FLIPPED: /* 4 to 1 */    \
    {                                              \
        s32 top = surface_row(&(surface)) * 8 + 4; \
                                                   \
        return top - (x) % 8 / 2;                  \
    }                                              \
                                                   \
    case SURFACE_SLOPE2_A: /* 0 to 3 */            \
    {                                              \
        s32 top = surface_row(&(surface)) * 8;     \
                                                   \
        return top + (x) % 8 / 2;                  \
    }                                              \
                                                   \
    case SURFACE_SLOPE2_B: /* 4 to 7 */            \
    {                                              \
        s32 top = surface_row(&(surface)) * 8;     \
        s32 drop = (x) % 8 / 2 + 4;                \
                                                   \
        return top + drop;                         \
    }                                              \
    }                                              \
                                                   \
    return surface_row(&(surface)) * 8

/* The y in pixels of the ground at x (24.8 fixed point). */
s16 tile_ring_ground_y(struct TileRing *ring, s32 pos)
{
    s32 x = pos >> 8;
    struct Surface surface;

    surface = ring->surfaces[(s16)(((u32)x >> 3) % ring->mapW)];
    RETURN_SURFACE_TOP_Y(surface, x);
}

static inline u16 ring_tile(struct TileRing *ring, u32 x, s32 row)
{
    return ring->srcMap[ring->mapW * row + (x >> 3)];
}

/* tile_ring_surface_below, which its caller has inline */
static inline struct Surface scan_rows_from(struct TileRing *ring, u32 x, u32 y)
{
    s32 row;
    struct Surface result;
    s16 col = (x >> 3) % ring->mapW;

    for (row = y >> 3; row < TILEMAP_ROWS; row++)
    {
        u16 tile = ring_tile(ring, x, row);

        result = tile_ring_tile_surface(ring, tile, row);
        if (result.row != TILEMAP_ROWS)
            return result;
    }

    return result;
}

/* The same for the first ground from 24 pixels above y on down, so that a floor higher up in the column
 * does not count. */
s16 tile_ring_ground_y_below(struct TileRing *ring, s32 xpos, s32 ypos)
{
    s32 x = xpos >> 8;
    struct Surface surface;

    surface = scan_rows_from(ring, x, (ypos >> 8) - 24);
    RETURN_SURFACE_TOP_Y(surface, x);
}

/* How steep the ground at pos is: 0 when flat, +-0x20 on a one-tile slope, +-0x10 on a two-tile one;
 * positive when it goes down to the right. */
s32 tile_ring_slope_step(struct TileRing *ring, s32 pos)
{
    struct Surface entry;
    s32 kind;

    entry = ring->surfaces[(s16)(((u32)(pos >> 8) >> 3) % ring->mapW)];
    kind = surface_kind(&entry);
    switch (kind)
    {
    case SURFACE_SOLID:
        return 0;
    case SURFACE_SLOPE:
        return 32;
    case SURFACE_SLOPE_FLIPPED:
        return -32;
    case SURFACE_SLOPE2_B_FLIPPED:
    case SURFACE_SLOPE2_A_FLIPPED:
        return -16;
    case SURFACE_SLOPE2_A:
    case SURFACE_SLOPE2_B:
        return 16;
    }

    return 0;
}

/* The angle (0x100 a turn) of the ground between two x positions. */
s32 tile_ring_ground_angle(struct TileRing *ring, s32 x, s32 y)
{
    s16 rowX = tile_ring_ground_y(ring, x);
    s16 rowY = tile_ring_ground_y(ring, y);

    return arc_tan2((y - x) >> 8, rowY - rowX) >> 8;
}

/* Looks up the ground of every map column. */
void tile_ring_scan_surfaces(struct TileRing *ring)
{
    struct Surface *table;
    struct Surface *entry;
    s32 col;

    for (col = 0; col < ring->mapW; col++)
    {
        table = ring->surfaces;
        entry = (struct Surface *)(col * 4 + (u32)table);
        *entry = tile_ring_scan_column(ring, col);
    }
}

/* The first ground tile from (x, y) on up. The flip bit is masked out, so every slope counts as not
 * flipped. */
struct Surface tile_ring_surface_above(struct TileRing *ring, u32 x, u32 y)
{
    s32 row;
    struct Surface result;
    s16 col = (x >> 3) % ring->mapW;

    for (row = y >> 3; row > 0; row--)
    {
        u16 tile = ring_tile(ring, x, row);

        result = tile_ring_tile_surface(ring, tile & TILE_NUM_MASK, row);
        if (result.row != TILEMAP_ROWS)
            return result;
    }

    return result;
}

/* The first ground tile from (x, y) on down. */
struct Surface tile_ring_surface_below(struct TileRing *ring, u32 x, u32 y)
{
    s32 row;
    struct Surface result;
    s16 col = (x >> 3) % ring->mapW;

    for (row = y >> 3; row < TILEMAP_ROWS; row++)
    {
        u16 tile = ring_tile(ring, x, row);

        result = tile_ring_tile_surface(ring, tile, row);
        if (result.row != TILEMAP_ROWS)
            return result;
    }

    return result;
}

/* The ground of the map column at x. */
struct Surface tile_ring_column_surface(struct TileRing *ring, u32 x)
{
    return ring->surfaces[(s16)((x >> 3) % ring->mapW)];
}

void tile_ring_copy_to_vram(struct TileRing *ring)
{
    DmaCopy32(3, ring->ring, ring->vramDest, sizeof(ring->ring));
}

/* Frees the unpacked map and the table of the ground. */
void tile_ring_free_buffers(struct TileRing *ring)
{
    if (ring->mapBuf != NULL)
    {
        heap_delete_array(ring->mapBuf);
        ring->mapBuf = NULL;
    }

    if (ring->surfaces != NULL)
    {
        heap_delete_array(ring->surfaces);
        ring->surfaces = NULL;
    }
}

/* Frees the ring's buffers. flags bit 0: the ring too. */
void tile_ring_destroy(struct TileRing *ring, u32 flags)
{
    tile_ring_free_buffers(ring);
    if (flags & 1)
        heap_delete(ring);
}

/* Constructor of a ring that has no buffers yet. */
struct TileRing *tile_ring_clear_buffers(struct TileRing *ring)
{
    ring->mapBuf = NULL;
    ring->surfaces = NULL;
    return ring;
}
