/* A background larger than its tile map (class TileRing): scrolling it in and where the ground is */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "gfx/sprite_draw.h"
#include "minigame/cart_common.h"
#include "minigame/tile_ring.h"
#include "minigame/ring_test.h"
#include "struct/obj_list.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "struct/vec.h"
#include "system/hardware.h"
#include "system/heap.h"
#include "system/main.h"
#include "system/task.h"
#include "system/unpack.h"

#define TILEMAP_ROWS  32
#define TILE_NUM_MASK 0x3FF /* BG tilemap entry: tile number */
#define TILE_HFLIP    0x400 /* BG tilemap entry: horizontal flip */

/* Sets up a tile ring for a packed map: unpacks the map into a heap buffer, looks up the ground of its
 * columns and fills the ring from the camera position (x, y in pixels) on. surfaces is not used, as that
 * table is made here. */
void TileRing::init_packed(const void *packedMap, s16 mapW, s16 mapH, s32 x, s32 y, s32 vramDest,
                           struct Surface *surfaces)
{
    s32 row;
    s32 col;

    srcMap = (u16 *)packedMap;
    mapBuf = new (1, "DCBF", 0) u16[mapH * mapW];
    this->surfaces = new (1, "DCBF", 0) Surface[mapW];
    gRamDecompressRoutine(packedMap, mapBuf);

    srcMap = mapBuf;
    this->vramDest = vramDest;
    this->mapW = mapW;
    this->mapH = mapH;

    lastX = x;
    lastY = y;
    tileCol = x / 8;
    tileRow = y / 8;

    this->cursor.col = tileCol;
    this->cursor.row = tileRow;

    scan_surfaces();

    struct RingCursor cursor = this->cursor;
    for (row = 0; row < 32; row++)
    {
        for (col = 0; col < 32; col++)
        {
            ring[cursor.row * 32 + cursor.col] = srcMap[(tileRow + row) * this->mapW + (col + tileCol)];
            cursor.col++;
        }

        cursor.row++;
    }
}

/* Sets up a tile ring for a map that is unpacked already, with the caller's table of its columns' ground. */
void TileRing::init(u16 *srcMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 vramDest, struct Surface *surfaces)
{
    s32 row;
    s32 col;

    this->srcMap = srcMap;
    this->vramDest = vramDest;
    this->surfaces = surfaces;
    this->mapW = mapW;
    this->mapH = mapH;

    lastX = x;
    lastY = y;
    tileCol = x / 8;
    tileRow = y / 8;

    this->cursor.col = tileCol;
    this->cursor.row = tileRow;

    struct RingCursor cursor = this->cursor;
    for (row = 0; row < 32; row++)
    {
        for (col = 0; col < 32; col++)
        {
            ring[cursor.row * 32 + cursor.col] = this->srcMap[(tileRow + row) * this->mapW + (col + tileCol)];
            cursor.col++;
        }

        cursor.row++;
    }
}

/* Moves the ring to a new camera position (x, y in pixels): each map column or row that comes into view
 * is copied into the ring in place of the one that left it. */
void TileRing::scroll(u32 x, u32 y)
{
    s32 i;

    if (x > lastX)
    {
        while ((x >> 3) != tileCol)
        {
            s16 srcCol = (tileCol + 32) % mapW;
            s16 srcRow = tileRow % mapH;

            struct RingCursor cursor = this->cursor;
            cursor.col += 32;

            /* Copies map column srcCol, from row srcRow on, into the this's column at the cursor (i is a loop variable) */
            for (i = 0; i < 32; i++)
            {
                ring[cursor.row * 32 + cursor.col] = srcMap[srcRow * mapW + srcCol];
                cursor.row++;
                srcRow = (srcRow + 1) % mapH;
            }

            this->cursor.col++;
            tileCol++;
        }
    }
    else if (x < lastX)
    {
        while ((x >> 3) != tileCol)
        {
            s16 srcCol = (tileCol - 1) % mapW;
            s16 srcRow = tileRow % mapH;

            struct RingCursor cursor = this->cursor;
            cursor.col--;

            /* Copies map column srcCol, from row srcRow on, into the this's column at the cursor (i is a loop variable) */
            for (i = 0; i < 32; i++)
            {
                ring[cursor.row * 32 + cursor.col] = srcMap[srcRow * mapW + srcCol];
                cursor.row++;
                srcRow = (srcRow + 1) % mapH;
            }

            this->cursor.col--;
            tileCol--;
        }
    }

    if (y > lastY)
    {
        while ((y >> 3) != tileRow)
        {
            s16 srcCol = tileCol % mapW;
            s16 srcRow = (tileRow + 32) % mapH;

            struct RingCursor cursor = this->cursor;
            cursor.row += 32;

            for (i = 0; i < 32; i++)
            {
                ring[cursor.row * 32 + cursor.col] = srcMap[srcRow * mapW + srcCol];
                cursor.col++;
                srcCol = (srcCol + 1) % mapW;
            }

            this->cursor.row++;
            tileRow++;
        }
    }
    else if (y < lastY)
    {
        while ((y >> 3) != tileRow)
        {
            s16 srcCol = tileCol % mapW;
            s16 srcRow = (tileRow - 1) % mapH;

            struct RingCursor cursor = this->cursor;
            cursor.row--;

            for (i = 0; i < 32; i++)
            {
                ring[cursor.row * 32 + cursor.col] = srcMap[srcRow * mapW + srcCol];
                cursor.col++;
                srcCol = (srcCol + 1) % mapW;
            }

            this->cursor.row--;
            tileRow--;
        }
    }

    lastX = x;
    lastY = y;
    tileCol = lastX / 8;
    tileRow = lastY / 8;
}

/* The surface of a tile in map row `row`: solid or a slope, which its horizontal flip mirrors. A tile
 * that is no ground gives row TILEMAP_ROWS. Knows fewer ground tiles than TileRing::scan_column. */
struct Surface TileRing::tile_surface(u16 tile, s32 row)
{
    struct Surface result;

    switch (tile & TILE_NUM_MASK)
    {
    case 0xA5 ... 0xA6:
    case 0xC0 ... 0xC4:
        result.kind = SURFACE_SOLID;
        result.row = row;

        return result;

    case 0xCF:
    case 0xF0:
        if (tile & TILE_HFLIP)
            result.kind = SURFACE_SLOPE_FLIPPED;
        else
            result.kind = SURFACE_SLOPE;

        result.row = row;

        return result;

    case 0xF1:
        if (tile & TILE_HFLIP)
            result.kind = SURFACE_SLOPE2_A_FLIPPED;
        else
            result.kind = SURFACE_SLOPE2_A;

        result.row = row;

        return result;

    case 0xF2:
        if (tile & TILE_HFLIP)
            result.kind = SURFACE_SLOPE2_B_FLIPPED;
        else
            result.kind = SURFACE_SLOPE2_B;

        result.row = row;

        return result;
    }

    result.kind = SURFACE_SOLID;
    result.row = TILEMAP_ROWS;

    return result;
}

/* The surface of the topmost ground tile in map column col, or row TILEMAP_ROWS when there is none. */
struct Surface TileRing::scan_column(u32 col)
{
    struct Surface result;
    s32 row;

    for (row = 0; row < TILEMAP_ROWS; row++)
    {
        u16 tile = srcMap[mapW * row + col];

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

            return result;

        case 0xCF:
        case 0xF0:
        case 0x1EF:
        case 0x210:
            if (tile & TILE_HFLIP)
                result.kind = SURFACE_SLOPE_FLIPPED;
            else
                result.kind = SURFACE_SLOPE;

            result.row = row;

            return result;

        case 0xF1:
        case 0x1A6:
            if (tile & TILE_HFLIP)
                result.kind = SURFACE_SLOPE2_A_FLIPPED;
            else
                result.kind = SURFACE_SLOPE2_A;

            result.row = row;

            return result;

        case 0xF2:
        case 0x1A7:
            if (tile & TILE_HFLIP)
                result.kind = SURFACE_SLOPE2_B_FLIPPED;
            else
                result.kind = SURFACE_SLOPE2_B;

            result.row = row;

            return result;
        }
    }

    result.kind = SURFACE_SOLID;
    result.row = TILEMAP_ROWS;

    return result;
}

/* Constructor of a ring that has no buffers yet. */
TileRing::TileRing()
{
    mapBuf = NULL;
    surfaces = NULL;
}

/* Frees the ring's buffers. flags bit 0: the ring too. */
TileRing::~TileRing()
{
    free_buffers();
}

/* Frees the unpacked map and the table of the ground. */
void TileRing::free_buffers()
{
    if (mapBuf != NULL)
    {
        delete[] mapBuf;
        mapBuf = NULL;
    }

    if (surfaces != NULL)
    {
        delete[] surfaces;
        surfaces = NULL;
    }
}

void TileRing::copy_to_vram()
{
    DmaCopy32(3, ring, vramDest, sizeof(ring));
}

/* The ground of the map column at x. */
struct Surface TileRing::column_surface(u32 x)
{
    s16 col = (x >> 3) % mapW;

    return surfaces[col];
}

/* The first ground tile from (x, y) on down. */
struct Surface TileRing::surface_below(u32 x, u32 y)
{
    s32 row;
    struct Surface result;
    s16 col = (x >> 3) % mapW;

    for (row = y >> 3; row < TILEMAP_ROWS; row++)
    {
        u16 tile = srcMap[mapW * row + (x >> 3)];

        result = tile_surface(tile, row);
        if (result.row != TILEMAP_ROWS)
            return result;
    }

    return result;
}

/* The first ground tile from (x, y) on up. The flip bit is masked out, so every slope counts as not
 * flipped. */
struct Surface TileRing::surface_above(u32 x, u32 y)
{
    s32 row;
    struct Surface result;
    s16 col = (x >> 3) % mapW;

    for (row = y >> 3; row > 0; row--)
    {
        u16 tile = srcMap[mapW * row + (x >> 3)];

        result = tile_surface(tile & TILE_NUM_MASK, row);
        if (result.row != TILEMAP_ROWS)
            return result;
    }

    return result;
}

/* Looks up the ground of every map column. */
void TileRing::scan_surfaces()
{
    struct Surface *table;
    struct Surface *entry;
    s32 col;

    for (col = 0; col < mapW; col++)
    {
        table = surfaces;
        entry = (struct Surface *)(col * 4 + (u32)table);
        *entry = scan_column(col);
    }
}

/* The y in pixels of the ground at x (24.8 fixed point). */
s16 TileRing::ground_y(s32 pos)
{
    s32 x = pos >> 8;
    struct Surface surface = column_surface(x);

    /* Returns the y in pixels of the surface's top at x within its tile */
    switch (surface.kind)
    {
    case SURFACE_SOLID:
        return surface.row * 8;

    case SURFACE_SLOPE: /* 0 to 7 */
        return surface.row * 8 + x % 8;

    case SURFACE_SLOPE_FLIPPED: /* 8 to 1 */
        return surface.row * 8 + (8 - x % 8);

    case SURFACE_SLOPE2_B_FLIPPED: /* 8 to 5 */
        return surface.row * 8 + 8 - x % 8 / 2;

    case SURFACE_SLOPE2_A_FLIPPED: /* 4 to 1 */
        return surface.row * 8 + (4 - x % 8 / 2);

    case SURFACE_SLOPE2_A: /* 0 to 3 */
        return surface.row * 8 + x % 8 / 2;

    case SURFACE_SLOPE2_B: /* 4 to 7 */
        return surface.row * 8 + 4 + x % 8 / 2;
    }

    return surface.row * 8;
}

/* The same for the first ground from 24 pixels above y on down, so that a floor higher up in the column
 * does not count. */
s16 TileRing::ground_y_below(s32 xpos, s32 ypos)
{
    s32 x = xpos >> 8;
    struct Surface surface;

    surface = surface_below(x, (ypos >> 8) - 24);

    /* Returns the y in pixels of the surface's top at x within its tile */
    switch (surface.kind)
    {
    case SURFACE_SOLID:
        return surface.row * 8;

    case SURFACE_SLOPE: /* 0 to 7 */
        return surface.row * 8 + x % 8;

    case SURFACE_SLOPE_FLIPPED: /* 8 to 1 */
        return surface.row * 8 + (8 - x % 8);

    case SURFACE_SLOPE2_B_FLIPPED: /* 8 to 5 */
        return surface.row * 8 + 8 - x % 8 / 2;

    case SURFACE_SLOPE2_A_FLIPPED: /* 4 to 1 */
        return surface.row * 8 + (4 - x % 8 / 2);

    case SURFACE_SLOPE2_A: /* 0 to 3 */
        return surface.row * 8 + x % 8 / 2;

    case SURFACE_SLOPE2_B: /* 4 to 7 */
        return surface.row * 8 + 4 + x % 8 / 2;
    }

    return surface.row * 8;
}

/* The angle (0x100 a turn) of the ground between two x positions. */
s32 TileRing::ground_angle(s32 x, s32 y)
{
    s16 rowX = ground_y(x);
    s16 rowY = ground_y(y);

    return arc_tan2((y - x) >> 8, rowY - rowX) >> 8;
}

/* How steep the ground at pos is: 0 when flat, +-0x20 on a one-tile slope, +-0x10 on a two-tile one;
 * positive when it goes down to the right. */
s32 TileRing::slope_step(s32 pos)
{
    struct Surface entry;
    s32 kind;

    entry = column_surface(pos >> 8);
    kind = entry.kind;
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
