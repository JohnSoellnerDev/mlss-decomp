#ifndef GUARD_STRUCT_TILE_RING_H
#define GUARD_STRUCT_TILE_RING_H

#include "global.h"

/* TileRing.cursor: where the next tile goes in the 32x32 ring */
struct RingCursor
{
    u8 col : 5;
    u8 row : 5;
    u8 rest : 6;
    u8 filler2[2];
};

/* Surface.kind */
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

/* The ground of a map column: the first row from the top whose tile is ground, and the shape of its top. */
struct Surface
{
    s32 row : 8; /* 0-31, or 32 when the column has no ground */
    s32 kind : 4; /* enum SurfaceKind */
    s32 rest : 20;
};

/* A scrolling background layer: a 32x32 tilemap that follows the camera over a larger map, and the
 * ground surface of every map column (effect/effect_scene.c). */
struct TileRing
{
    u16 ring[0x400];
    struct RingCursor cursor;
    u16 *mapBuf;    /* the unpacked map (tile_ring_init_packed) */
    u16 *srcMap;
    struct Surface *surfaces; /* of each map column (tile_ring_scan_surfaces) */
    u32 vramDest;   /* where tile_ring_copy_to_vram copies the ring to */
    s32 lastX;
    s32 lastY;
    u16 tileCol;
    u16 tileRow;
    u16 mapW;
    u16 mapH;
};

#endif // GUARD_STRUCT_TILE_RING_H
