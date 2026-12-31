#ifndef GUARD_STRUCT_CANVAS_H
#define GUARD_STRUCT_CANVAS_H

#include "global.h"

/* Bytes of the canvas's tiles: 32 x 20 tiles with 16 colours */
#define CANVAS_TILES_SIZE 0x5000

/* A picture as large as the screen to draw lines and polygons on (Canvas()), shown on a background */
class Canvas
{
public:
    u8 *bitmap;    /* two pixels a byte (the left one in the low nibble), 0x80 bytes a row */
    u8 *tiles;     /* the same picture as tiles, right behind the bitmap */
    s16 *spans;    /* the first and the last column of each row of the polygon that is being drawn */
    u16 tilesVram; /* where the tiles go in VRAM */
    u16 mapVram;   /* where the tile map goes */
    u8 palette;    /* never read: the tile map always takes palette 15 */
    void (*makeTiles)(u8 *bitmap, u8 *tiles, u8 *bitmapAgain); /* canvas_make_tiles_arm, copied to RAM */
    void (*clearSpans)(s16 *spans);                            /* canvas_clear_spans_arm, copied to RAM */

    Canvas(u16 tilesVram, u16 mapVram, u8 palette);
    ~Canvas();
    bool clip_line(s16 *x0, s16 *y0, s16 *x1, s16 *y1);
    void draw_line_double_step(s16 x0, s16 y0, s16 x1, s16 y1, u8 color);
    void draw_line(s16 x0, s16 y0, s16 x1, s16 y1, u8 color);
    void draw_edge(s16 x0, s16 y0, s16 x1, s16 y1);
    void fill_spans(u8 color);
    void upload_tiles();
    void upload_map();
    void draw_triangle(s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, u8 color, bool cull);
    void draw_quad(s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, s16 x3, s16 y3, u8 color, bool cull);
    void make_tiles();
    void fill(u32 value);
};

extern u8 canvas_clear_spans_arm[];
extern u8 canvas_clear_spans_arm_end[];
extern u8 canvas_make_tiles_arm[];
extern u8 canvas_make_tiles_arm_end[];

#endif /* GUARD_STRUCT_CANVAS_H */
