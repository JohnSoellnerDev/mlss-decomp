#ifndef GUARD_STRUCT_CANVAS_H
#define GUARD_STRUCT_CANVAS_H

#include "global.h"

/* The sides of the screen a point lies beyond. */
enum
{
    OUT_LEFT = 1,
    OUT_RIGHT = 2,
    OUT_TOP = 4,
    OUT_BOTTOM = 8,
};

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

    /* Cuts off what is above or below the screen. Returns 0 when nothing of the line is left. */
    bool clip_edge_rows(s16 *x0, s16 *y0, s16 *x1, s16 *y1)
    {
        u8 out0;
        u8 out1;

        out0 = 0;
        out1 = 0;

        if (*y0 < 0)
            out0 |= OUT_TOP;
        else if (*y0 > SCREEN_HEIGHT - 1)
            out0 |= OUT_BOTTOM;

        if (*y1 < 0)
            out1 |= OUT_TOP;
        else if (*y1 > SCREEN_HEIGHT - 1)
            out1 |= OUT_BOTTOM;

        if (out0 == 0 && out1 == 0)
            return true;
        if (out0 & out1)
            return false;

        if (out0 != 0)
        {
            if (out0 & OUT_TOP)
            {
                *x0 += (*x1 - *x0) * (0 - *y0) / (*y1 - *y0);
                *y0 = 0;
            }
            else if (out0 & OUT_BOTTOM)
            {
                *x0 += (*x1 - *x0) * (SCREEN_HEIGHT - 1 - *y0) / (*y1 - *y0);
                *y0 = SCREEN_HEIGHT - 1;
            }
        }

        if (out1 != 0)
        {
            if (out1 & OUT_TOP)
            {
                *x1 = *x0 + (*x1 - *x0) * (0 - *y0) / (*y1 - *y0);
                *y1 = 0;
            }
            else if (out1 & OUT_BOTTOM)
            {
                *x1 = *x0 + (*x1 - *x0) * (SCREEN_HEIGHT - 1 - *y0) / (*y1 - *y0);
                *y1 = SCREEN_HEIGHT - 1;
            }
        }

        return true;
    }

    /* Moves the end x, y of the line from x0, y0 to x1, y1 to the edge of the screen. Returns 0 when the line
     * does not meet the screen at the sides the end lies beyond. */
    s32 clip_line_end(u8 out, s16 *x, s16 *y, s16 *x0, s16 *y0, s16 *x1, s16 *y1)
    {
        if (out & OUT_LEFT)
        {
            s32 to = *y1, from = *y0;
            s32 yEdge = (to - from) * (0 - *x0) / (*x1 - *x0) + from;

            if (yEdge >= 0 && yEdge < SCREEN_HEIGHT)
            {
                *x = 0;
                *y = yEdge;
                return 1;
            }
        }
        else if (out & OUT_RIGHT)
        {
            s32 to = *y1, from = *y0;
            s32 yEdge = (to - from) * (SCREEN_WIDTH - 1 - *x0) / (*x1 - *x0) + from;

            if (yEdge >= 0 && yEdge < SCREEN_HEIGHT)
            {
                *x = SCREEN_WIDTH - 1;
                *y = yEdge;
                return 1;
            }
        }

        if (out & OUT_TOP)
        {
            s32 to = *x1, from = *x0;
            s32 xEdge = (to - from) * (0 - *y0) / (*y1 - *y0) + from;

            if (xEdge >= 0 && xEdge < SCREEN_WIDTH)
            {
                *x = xEdge;
                *y = 0;
                return 1;
            }
        }
        else if (out & OUT_BOTTOM)
        {
            s32 to = *x1, from = *x0;
            s32 xEdge = (to - from) * (SCREEN_HEIGHT - 1 - *y0) / (*y1 - *y0) + from;

            if (xEdge >= 0 && xEdge < SCREEN_WIDTH)
            {
                *x = xEdge;
                *y = SCREEN_HEIGHT - 1;
                return 1;
            }
        }

        return 0;
    }

    Canvas(u16 tilesVram, u16 mapVram, u8 palette);
    ~Canvas();

    /* Clipping, lines and shapes */
    bool clip_line(s16 *x0, s16 *y0, s16 *x1, s16 *y1);
    void draw_line_double_step(s16 x0, s16 y0, s16 x1, s16 y1, u8 color);
    void draw_line(s16 x0, s16 y0, s16 x1, s16 y1, u8 color);
    void draw_edge(s16 x0, s16 y0, s16 x1, s16 y1);
    void draw_triangle(s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, u8 color, bool cull);
    void draw_quad(s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, s16 x3, s16 y3, u8 color, bool cull);

    /* Filling and the tiles */
    void fill_spans(u8 color);
    void fill(u32 value);
    void make_tiles();
    void upload_tiles();
    void upload_map();
};

extern u8 canvas_clear_spans_arm[];
extern u8 canvas_clear_spans_arm_end[];
extern u8 canvas_make_tiles_arm[];
extern u8 canvas_make_tiles_arm_end[];

#endif /* GUARD_STRUCT_CANVAS_H */
