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

/* A scrolling background layer: a 32x32 tilemap that follows the camera over a larger map, and the
 * ground surface of every map column (effect/effect_scene.c). */
struct TileRing
{
    u16 ring[0x400];
    struct RingCursor cursor;
    u16 *mapBuf;    /* the unpacked map (obj_setup_tiles) */
    u16 *srcMap;
    u32 *surfaces;  /* struct RowClass for each map column (obj_build_tile_table) */
    u32 vramDest;   /* where dma3_copy_tilemap copies the ring to */
    s32 lastX;
    s32 lastY;
    u16 tileCol;
    u16 tileRow;
    u16 mapW;
    u16 mapH;
};

#endif // GUARD_STRUCT_TILE_RING_H
