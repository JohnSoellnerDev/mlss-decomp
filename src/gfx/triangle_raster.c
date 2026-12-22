/* Filled triangles and quads on a canvas (struct Canvas), and how it gets onto the screen. */

#include "global.h"
#include "gfx/triangle_raster.h"
#include "struct/canvas.h"
#include "system/agb_main.h"
#include "agb/libagbsyscall.h"

/* Cuts off what is above or below the screen. Returns 0 when nothing of the line is left. */
static inline u8 clip_edge_rows(s16 *x0, s16 *y0, s16 *x1, s16 *y1)
{
    u8 code0;
    u8 code1;

    code0 = 0;
    code1 = 0;
    if (*y0 < 0)
        code0 |= 4;
    else if (*y0 > 0x9F)
        code0 |= 8;
    if (*y1 < 0)
        code1 |= 4;
    else if (*y1 > 0x9F)
        code1 |= 8;

    if (code0 == 0 && code1 == 0)
        return 1;
    if (code0 & code1)
        return 0;

    if (code0 != 0)
    {
        if (code0 & 4)
        {
            *x0 += (*x1 - *x0) * (0 - *y0) / (*y1 - *y0);
            *y0 = 0;
        }
        else if (code0 & 8)
        {
            *x0 += (*x1 - *x0) * (0x9F - *y0) / (*y1 - *y0);
            *y0 = 0x9F;
        }
    }
    if (code1 != 0)
    {
        if (code1 & 4)
        {
            *x1 = *x0 + (*x1 - *x0) * (0 - *y0) / (*y1 - *y0);
            *y1 = 0;
        }
        else if (code1 & 8)
        {
            *x1 = *x0 + (*x1 - *x0) * (0x9F - *y0) / (*y1 - *y0);
            *y1 = 0x9F;
        }
    }
    return 1;
}

/* Makes a row of the span table take in column x */
#define WIDEN_ROW(row, x) \
    if ((row)[0] > (x))   \
        (row)[0] = (x);   \
    if ((row)[1] < (x))   \
        (row)[1] = (x);

/* Takes a line, with its parts above and below the screen cut off, into the span table. */
void canvas_draw_edge(struct Canvas *canvas, s16 x0, s16 y0, s16 x1, s16 y1)
{
    s16 ax;
    s16 ay;
    s16 sx;
    s16 sy;
    s32 yNeg;

    if (!clip_edge_rows(&x0, &y0, &x1, &y1))
        return;
    ax = x1 - x0;
    ay = y1 - y0;
    if (ax == 0 && ay == 0)
        return;
    sx = 1;
    if (ax < 0)
    {
        sx = -1;
        ax = -ax;
    }
    yNeg = ay < 0;
    sy = 2;
    if (yNeg)
    {
        sy = -2;
        ay = -ay;
    }
    if (ax >= ay)
    {
        s16 err;
        s16 *rowA;
        s16 *rowB;
        s32 i;

        err = -ax;
        rowA = canvas->spans + y0 * 2;
        rowB = canvas->spans + y1 * 2;
        for (i = 0; i < (ax + 1) / 2; i++)
        {
            WIDEN_ROW(rowA, x0)
            WIDEN_ROW(rowB, x1)
            x0 += sx;
            x1 -= sx;
            err += ay * 2;
            if (err >= 0)
            {
                rowA += sy;
                rowB -= sy;
                err -= ax * 2;
            }
        }
        if ((u8)(ax ^ 1) & 1)
        {
            WIDEN_ROW(rowA, x0)
        }
    }
    else
    {
        s16 err;
        s16 *rowA;
        s16 *rowB;
        s32 i;

        err = -ay;
        rowA = canvas->spans + y0 * 2;
        rowB = canvas->spans + y1 * 2;
        for (i = 0; i < (ay + 1) / 2; i++)
        {
            WIDEN_ROW(rowA, x0)
            WIDEN_ROW(rowB, x1)
            rowA += sy;
            rowB -= sy;
            err += ax * 2;
            if (err >= 0)
            {
                x0 += sx;
                x1 -= sx;
                err -= ay * 2;
            }
        }
        if ((u8)(ay ^ 1) & 1)
        {
            WIDEN_ROW(rowA, x0)
        }
    }
}

/* Fills the rows of the span table with a colour. */
void canvas_fill_spans(struct Canvas *canvas, u8 color)
{
    s16 *span = canvas->spans;
    u8 *line = canvas->bitmap;
    s32 row;
    s32 one;

    for (row = 0; row < 160; row++, span += 2, line += 0x80)
    {
        s16 x0 = span[0];
        s16 x1 = span[1];

        if (x0 <= x1)
        {
            u8 *p;
            s16 n;

            if (x0 < 0)
                x0 = 0;
            if (x1 > 239)
                x1 = 239;
            p = line + x0 / 2;
            n = x1 - x0 + 1;
            if (x0 & 1)
            {
                *p = (*p & 0xF) | (color << 4);
                p++;
                n--;
            }
            if (n > 1)
            {
                u8 fill = color | (color << 4);
                s32 m;

                for (m = n / 2; m != 0; m--)
                {
                    *p++ = fill;
                }
            }

            one = 1;

            if (n & one)
                *p = (*p & 0xF0) | color;
        }
    }
}

/* The tiles go to VRAM in four parts, with the interrupts off for each. */
#define CHUNK_SIZE (CANVAS_TILES_SIZE / 4)

#define UPLOAD_CHUNK(canvas, n)                                                                      \
    REG_IME = 0;                                                                                     \
    dma_copy_or_queue((canvas)->tiles + (n) * CHUNK_SIZE,                                            \
                      (void *)(VRAM + (n) * CHUNK_SIZE + (canvas)->tilesVram), CHUNK_SIZE, 0x20, 0); \
    REG_IME = 1

#define CANCEL_CHUNK(canvas, n)                                        \
    REG_IME = 0;                                                       \
    dma_cancel_request(VRAM + (n) * CHUNK_SIZE + (canvas)->tilesVram); \
    REG_IME = 1

/* Shows the picture: copies the tiles to VRAM. */
void canvas_upload_tiles(struct Canvas *canvas)
{
    UPLOAD_CHUNK(canvas, 0);
    UPLOAD_CHUNK(canvas, 1);
    UPLOAD_CHUNK(canvas, 2);
    UPLOAD_CHUNK(canvas, 3);
}

/* Fills the bitmap with one colour. */
void canvas_fill(struct Canvas *canvas, u32 value)
{
    register u32 nibble asm("r3") = value;
    register u32 word asm("r1");
    u32 shifted;

    word = (nibble << 4) | nibble;
    shifted = nibble << 8;
    word |= shifted;
    shifted = nibble << 12;
    word |= shifted;
    shifted = nibble << 16;
    word |= shifted;
    shifted = nibble << 20;
    word |= shifted;
    shifted = nibble << 24;
    word |= shifted;
    shifted = nibble << 28;
    word |= shifted;
    CpuFastFill(word, canvas->bitmap, CANVAS_TILES_SIZE);
}

/* Turns the bitmap into tiles. */
void canvas_make_tiles(struct Canvas *canvas)
{
    canvas->makeTiles(canvas->bitmap, canvas->tiles, canvas->bitmap);
}

/* Fills the quad 0-1-3-2. With cull set, nothing is drawn when it shows its back. */
void canvas_draw_quad(struct Canvas *canvas, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, s16 x3, s16 y3,
                      u8 color, struct CullFlag cull)
{
    if (cull.enabled)
    {
        s16 dx1 = x1 - x0;
        s16 dx2 = x2 - x1;
        s16 dy1 = y1 - y0;
        s16 dy2 = y2 - y1;

        if (dx1 * dy2 - dy1 * dx2 < 0)
            return;
    }
    canvas->clearSpans(canvas->spans);
    canvas_draw_edge(canvas, x0, y0, x1, y1);
    canvas_draw_edge(canvas, x1, y1, x3, y3);
    canvas_draw_edge(canvas, x3, y3, x2, y2);
    canvas_draw_edge(canvas, x2, y2, x0, y0);
    canvas_fill_spans(canvas, color);
}

/* Fills a triangle, with the same rule for its back. */
void canvas_draw_triangle(struct Canvas *canvas, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, u8 color,
                          struct CullFlag cull)
{
    if (cull.enabled)
    {
        s16 dx1 = x1 - x0;
        s16 dx2 = x2 - x1;
        s16 dy1 = y1 - y0;
        s16 dy2 = y2 - y1;

        if (dx1 * dy2 - dy1 * dx2 < 0)
            return;
    }
    canvas->clearSpans(canvas->spans);
    canvas_draw_edge(canvas, x0, y0, x1, y1);
    canvas_draw_edge(canvas, x1, y1, x2, y2);
    canvas_draw_edge(canvas, x2, y2, x0, y0);
    canvas_fill_spans(canvas, color);
}

/* Writes the tile map that shows the tiles one after the other. The tiles' own memory is used to build
 * it. */
void canvas_upload_map(struct Canvas *canvas)
{
    u16 *dst = (u16 *)canvas->tiles;
    s32 i;

    for (i = 0; i <= 0x27F; i++)
    {
        *dst = (((canvas->tilesVram & 0x7FFF) >> 5) + i) | 0xF000;
        dst++;
    }
    dma_copy_or_queue(canvas->tiles, (void *)(VRAM + canvas->mapVram), 0x500, 0x20, 0);
}

/* Destructor of a canvas; with bit 0 of flags its memory goes too. */
void canvas_destroy(struct Canvas *canvas, u32 flags)
{
    CANCEL_CHUNK(canvas, 0);
    CANCEL_CHUNK(canvas, 1);
    CANCEL_CHUNK(canvas, 2);
    CANCEL_CHUNK(canvas, 3);
    if (canvas->clearSpans != NULL)
    {
        heap_delete_array(canvas->clearSpans);
    }
    if (canvas->makeTiles != NULL)
    {
        heap_delete_array(canvas->makeTiles);
    }
    if (canvas->spans != NULL)
    {
        heap_delete_array(canvas->spans);
    }
    if (canvas->bitmap != NULL)
    {
        heap_delete_array(canvas->bitmap);
    }
    if (flags & 1)
    {
        heap_delete(canvas);
    }
}
