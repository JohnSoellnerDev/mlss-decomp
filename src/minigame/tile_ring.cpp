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

/* ==========================================================================
 * Setting up the ring: the map and its ground
 * ========================================================================== */

/* Sets up a tile ring for a packed map: unpacks the map into a heap buffer, looks up the ground of its
 * columns and fills the ring from the camera position (x, y in pixels) on. surfaces is not used, as that
 * table is made here. */
void TileRing::init_packed(const void *packedMap, s16 mapW, s16 mapH, s32 x, s32 y, s32 vramDest,
                           Surface *surfaces)
{
    /* the packed map is unpacked into a new buffer, with one surface entry per column */
    srcMap = packedMap;
    mapBuf = new (HEAP_EWRAM, "DCBF", false) u16[mapH * mapW];
    this->surfaces = new (HEAP_EWRAM, "DCBF", false) Surface[mapW];
    gRamDecompressRoutine(packedMap, mapBuf);

    srcMap = mapBuf;
    this->vramDest = vramDest;
    this->mapW = mapW;
    this->mapH = mapH;

    /* the camera position is remembered, in pixels and in tiles */
    lastX = x;
    lastY = y;
    tileCol = x / 8;
    tileRow = y / 8;

    this->cursor.col = tileCol;
    this->cursor.row = tileRow;
    scan_surfaces();
    RingCursor cursor = this->cursor;

    /* a 32 by 32 block of the map at the camera goes into the ring */
    for (s32 row = 0; row < 32; row++)
    {
        for (s32 col = 0; col < 32; col++)
        {
            ring[cursor.row * 32 + cursor.col] = srcMap[(tileRow + row) * this->mapW + (col + tileCol)];
            cursor.col++;
        }

        cursor.row++;
    }
}

/* Sets up a tile ring for a map that is unpacked already, with the caller's table of its columns' ground. */
void TileRing::init(u16 *srcMap, u16 mapW, u16 mapH, s32 x, s32 y, s32 vramDest, Surface *surfaces)
{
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
    RingCursor cursor = this->cursor;

    for (s32 row = 0; row < 32; row++)
    {
        for (s32 col = 0; col < 32; col++)
        {
            ring[cursor.row * 32 + cursor.col] = this->srcMap[(tileRow + row) * this->mapW + (col + tileCol)];
            cursor.col++;
        }

        cursor.row++;
    }
}

/* ==========================================================================
 * Scrolling: new columns and rows come into view
 * ========================================================================== */

/* Moves the ring to a new camera position (x, y in pixels): each map column or row that comes into view
 * is copied into the ring in place of the one that left it. */
void TileRing::scroll(u32 x, u32 y)
{
    s32 i;

    /* the camera moves right: the column 32 tiles further right is copied in */
    if (x > lastX)
    {
        while (x >> 3 != tileCol)
        {
            s16 srcCol = (tileCol + 32) % mapW;
            s16 srcRow = tileRow % mapH;
            RingCursor cursor = this->cursor;

            cursor.col += 32;

            /* Copies a column of the map into the ring's column at the cursor */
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
        /* the camera moves left: the column to the left comes in */
        while (x >> 3 != tileCol)
        {
            s16 srcCol = (tileCol - 1) % mapW;
            s16 srcRow = tileRow % mapH;
            RingCursor cursor = this->cursor;

            cursor.col--;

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

    /* the camera moves down: the row 32 tiles lower is copied in */
    if (y > lastY)
    {
        while (y >> 3 != tileRow)
        {
            s16 srcCol = tileCol % mapW;
            s16 srcRow = (tileRow + 32) % mapH;
            RingCursor cursor = this->cursor;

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
        /* the camera moves up: the row above comes in */
        while (y >> 3 != tileRow)
        {
            s16 srcCol = tileCol % mapW;
            s16 srcRow = (tileRow - 1) % mapH;
            RingCursor cursor = this->cursor;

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

    /* the ring now matches the new position */
    lastX = x;
    lastY = y;
    tileCol = lastX / 8;
    tileRow = lastY / 8;
}

/* ==========================================================================
 * The surface of a tile and the ground of a column
 * ========================================================================== */

/* The surface of a tile in map row `row`: solid or a slope, which its horizontal flip mirrors. A tile
 * that is no ground gives row TILEMAP_ROWS. Knows fewer ground tiles than TileRing::scan_column. */
Surface TileRing::tile_surface(u16 tile, s32 row)
{
    Surface result;

    switch (tile & TILE_NUM_MASK)
    {
    /* these tiles are solid ground */
    case 0xA5 ... 0xA6:
    case 0xC0 ... 0xC4:
        result.kind = SURFACE_SOLID;
        result.row = row;
        return result;

    /* slopes: the flip decides which way they lean */
    case 0xCF:
    case 0xF0:
        if (tile & TILE_HFLIP)
            result.kind = SURFACE_SLOPE_FLIPPED;
        else
            result.kind = SURFACE_SLOPE;

        result.row = row;
        return result;

    /* a second kind of slope */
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
Surface TileRing::scan_column(u32 col)
{
    Surface result;

    /* the column is read from the top down; the first ground tile decides */
    for (s32 row = 0; row < TILEMAP_ROWS; row++)
    {
        u16 tile = srcMap[mapW * row + col];

        /* the tile number says whether it is solid ground or a slope */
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
            /* a slope; a flipped tile slopes the other way */
            if (tile & TILE_HFLIP)
                result.kind = SURFACE_SLOPE_FLIPPED;
            else
                result.kind = SURFACE_SLOPE;

            result.row = row;
            return result;

        case 0xF1:
        case 0x1A6:
            /* a slope over two tiles; a flipped one slopes the other way */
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

    /* no ground in the column: the row is past the last row of the map */
    result.kind = SURFACE_SOLID;
    result.row = TILEMAP_ROWS;
    return result;
}

/* ==========================================================================
 * The buffers of the ring
 * ========================================================================== */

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

/* ==========================================================================
 * Looking up the ground of a point or a column
 * ========================================================================== */

/* The ground of the map column at x. */
Surface TileRing::column_surface(u32 x)
{
    s16 col = (x >> 3) % mapW;

    return surfaces[col];
}

/* The first ground tile from (x, y) on down. */
Surface TileRing::surface_below(u32 x, u32 y)
{
    Surface result;
    s16 col = (x >> 3) % mapW;

    for (s32 row = y >> 3; row < TILEMAP_ROWS; row++)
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
Surface TileRing::surface_above(u32 x, u32 y)
{
    Surface result;
    s16 col = (x >> 3) % mapW;

    for (s32 row = y >> 3; row > 0; row--)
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
    for (s32 col = 0; col < mapW; col++)
        surfaces[col] = scan_column(col);
}

/* ==========================================================================
 * The height and slope of the ground
 * ========================================================================== */

/* The y in pixels of the ground at x (24.8 fixed point). */
s16 TileRing::ground_y(s32 pos)
{
    s32 x = pos >> 8;
    Surface surface = column_surface(x);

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
    Surface surface = surface_below(x, (ypos >> 8) - 24);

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
    Surface entry = column_surface(pos >> 8);
    s32 kind = entry.kind;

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
