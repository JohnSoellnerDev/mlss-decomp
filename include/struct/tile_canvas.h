#ifndef GUARD_STRUCT_TILE_CANVAS_H
#define GUARD_STRUCT_TILE_CANVAS_H

#include "global.h"

/* A 16x16-tile 4bpp canvas on a BG layer (tilemap_obj_init): its tiles are drawn in a RAM buffer
   and copied to the char block, with the drawing routines (fill_rect_4bpp_clip up to
   frame_9slice_tiles) copied to RAM. */
struct TileCanvas
{
    void *tilesBlock;
    u32 *tiles; /* tilesBlock aligned to 32 bytes: 0x2000 bytes of tiles */
    void *spansBlock;
    u32 *spans; /* spansBlock aligned to 4 bytes: 0x400 bytes, the filled rows of a polygon */
    u8 *charBase; /* the char block in VRAM */
    u16 *mapBase; /* the screen block in VRAM */
    u16 *palette; /* its palette in the shadow */
    void *codeBlock;
    u8 *code; /* codeBlock aligned to 4 bytes: the RAM copy of the drawing routines */
    s32 scrollX;
    s32 scrollY;
    vu16 *hofs; /* the layer's scroll shadows */
    vu16 *vofs;
    u8 hasSpans;
};

#endif // GUARD_STRUCT_TILE_CANVAS_H
