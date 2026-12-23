#ifndef GUARD_STRUCT_CANVAS_H
#define GUARD_STRUCT_CANVAS_H

#include "global.h"

/* Bytes of the canvas's tiles: 32 x 20 tiles with 16 colours */
#define CANVAS_TILES_SIZE 0x5000

/* A picture as large as the screen to draw lines and polygons on (canvas_init), shown on a background */
struct Canvas
{
    u8 *bitmap;     /* two pixels a byte (the left one in the low nibble), 0x80 bytes a row */
    u8 *tiles;      /* the same picture as tiles, right behind the bitmap */
    s16 *spans;     /* the first and the last column of each row of the polygon that is being drawn */
    u16 tilesVram;  /* where the tiles go in VRAM */
    u16 mapVram;    /* where the tile map goes */
    u8 palette;     /* never read: the tile map always takes palette 15 */
    void (*makeTiles)(u8 *bitmap, u8 *tiles, u8 *bitmapAgain); /* canvas_make_tiles_arm, copied to RAM */
    void (*clearSpans)(s16 *spans);                            /* canvas_clear_spans_arm, copied to RAM */
};

extern u8 canvas_clear_spans_arm[];
extern u8 canvas_clear_spans_arm_end[];
extern u8 canvas_make_tiles_arm[];
extern u8 canvas_make_tiles_arm_end[];

#endif /* GUARD_STRUCT_CANVAS_H */
