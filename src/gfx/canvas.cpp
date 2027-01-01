/* Drawing on a canvas (class Canvas): set-up, lines, filled triangles and quads, and how it gets onto the
 * screen. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "gfx/sprite.h"
#include "struct/canvas.h"
#include "system/dma_queue.h"
#include "system/heap.h"

/* ==========================================================================
 * Plotting pixels on a canvas
 * ========================================================================== */

/* Sets a pixel. */
static void plot_4bpp(Canvas *canvas, s16 x, s16 y, s16 color)
{
    u8 *p = canvas->bitmap + (y * 256 + x) / 2;
    s16 odd = x & 1;

    if (odd)
    {
        *p = (*p & 0xF) | (color * 16);
    }
    else
    {
        *p &= 0xF0;
        *p |= color;
    }
}

/* The tiles go to VRAM in four parts, with the interrupts off for each. */
#define CHUNK_SIZE (CANVAS_TILES_SIZE / 4)

/* ==========================================================================
 * Setting up a canvas and cutting lines
 * ========================================================================== */

/* Makes a canvas whose tiles and tile map go to the given places in VRAM, and copies the two routines that
 * work on it to RAM. */
Canvas::Canvas(u16 tilesVram, u16 mapVram, u8 palette)
{
    bitmap = new (HEAP_EWRAM, "BMPB", true) u8[2 * CANVAS_TILES_SIZE];
    tiles = bitmap + CANVAS_TILES_SIZE;
    spans = new (HEAP_IWRAM, "PBUF", true) s16[SCREEN_HEIGHT * 2];

    u32 size = canvas_make_tiles_arm_end - canvas_make_tiles_arm;
    void *buf = new (HEAP_IWRAM, "B2TF", false) u8[size];
    makeTiles = buf;
    CpuCopy32(canvas_make_tiles_arm, buf, size);

    u32 clearSize = canvas_clear_spans_arm_end - canvas_clear_spans_arm;
    buf = new (HEAP_IWRAM, "PBCF", false) u8[clearSize];
    clearSpans = buf;
    CpuCopy32(canvas_clear_spans_arm, buf, clearSize);

    this->tilesVram = tilesVram;
    this->mapVram = mapVram;
    this->palette = palette;
    dma_copy_or_queue(tiles, BG_VRAM + tilesVram, CANVAS_TILES_SIZE, 32, DMA_NEXT_VBLANK);
}

/* Cuts a line off at the edges of the screen (Cohen-Sutherland). Returns 0 when nothing of it is left.
 * canvas is not used. */
bool Canvas::clip_line(s16 *x0, s16 *y0, s16 *x1, s16 *y1)
{
    u8 out0 = 0;
    u8 out1 = 0;

    /* each point gets a bit for each edge of the screen it is beyond */
    if (*x0 < 0)
        out0 = OUT_LEFT;
    else if (*x0 > SCREEN_WIDTH - 1)
        out0 = OUT_RIGHT;

    if (*y0 < 0)
        out0 |= OUT_TOP;
    else if (*y0 > SCREEN_HEIGHT - 1)
        out0 |= OUT_BOTTOM;

    if (*x1 < 0)
        out1 = OUT_LEFT;
    else if (*x1 > SCREEN_WIDTH - 1)
        out1 = OUT_RIGHT;

    if (*y1 < 0)
        out1 |= OUT_TOP;
    else if (*y1 > SCREEN_HEIGHT - 1)
        out1 |= OUT_BOTTOM;

    if (out0 == 0 && out1 == 0)
        return true;

    /* both ends are past the same edge: nothing is left */
    if (out0 & out1)
        return false;

    /* each end outside the screen is cut back to the edge, the start first */
    if (out0 != 0 && !this->clip_line_end(out0, x0, y0, x0, y0, x1, y1))
        return false;

    if (out1 != 0 && !this->clip_line_end(out1, x1, y1, x0, y0, x1, y1))
        return false;

    return true;
}

/* ==========================================================================
 * Drawing lines
 * ========================================================================== */

/* Draws a line from both ends to the middle, two pixels at a time (Wu's double-step algorithm); the last
 * one to three pixels are drawn from the start. For steep lines the error terms are wrong: dy * 4 should
 * be dx * 4, and (dy - dx) * 2 should be (dx - dy) * 2. Never used. */
void Canvas::draw_line_double_step(s16 x0, s16 y0, s16 x1, s16 y1, u8 color)
{
    /* the line is cut to the screen; a line that is outside draws nothing */
    if (!clip_line(&x0, &y0, &x1, &y1))
        return;

    /* the length along x and y, and the direction of each step */
    s16 dx = x1 - x0;
    s16 dy = y1 - y0;
    s16 sx, sy;

    if (dx >= 0)
    {
        sx = 1;
    }
    else
    {
        sx = -1;
        dx = -dx;
    }

    if (dy >= 0)
    {
        sy = 1;
    }
    else
    {
        sy = -1;
        dy = -dy;
    }

    /* mostly along x: each step moves x, and y now and then */
    if (dx >= dy)
    {
        s32 i;
        s16 err = -dx;

        /* very flat: each step draws four pixels, two from each end */
        if (dx >= dy * 2)
        {
            s32 j;

            for (j = 0; j < (dx + 1) / 4; j++)
            {
                err += dy * 4;

                /* the error term decides whether the ends move in y in this step */
                if (err < 0)
                {
                    plot_4bpp(this, x0, y0, color);
                    plot_4bpp(this, x1, y1, color);
                    plot_4bpp(this, x0 + sx, y0, color);
                    plot_4bpp(this, x1 - sx, y1, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                }
                else if (err < dy * 2)
                {
                    plot_4bpp(this, x0, y0, color);
                    plot_4bpp(this, x1, y1, color);
                    plot_4bpp(this, x0 + sx, y0, color);
                    plot_4bpp(this, x1 - sx, y1, color);

                    x0 += sx * 2;
                    x1 -= sx * 2;
                    y0 += sy;
                    y1 -= sy;
                    err -= dx * 2;
                }
                else
                {
                    plot_4bpp(this, x0, y0, color);
                    plot_4bpp(this, x1, y1, color);
                    y0 += sy;
                    y1 -= sy;

                    plot_4bpp(this, x0 + sx, y0, color);
                    plot_4bpp(this, x1 - sx, y1, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                    err -= dx * 2;
                }
            }
        }
        else
        {
            s32 j;

            /* a slope between one and two: some steps move y, others do not */
            for (j = 0; j < (dx + 1) / 4; j++)
            {
                err += dy * 4 - dx * 2;
                if (err >= 0)
                {
                    plot_4bpp(this, x0, y0, color);
                    plot_4bpp(this, x1, y1, color);
                    plot_4bpp(this, x0 + sx, y0 + sy, color);
                    plot_4bpp(this, x1 - sx, y1 - sy, color);

                    x0 += sx * 2;
                    x1 -= sx * 2;
                    y0 += sy * 2;
                    y1 -= sy * 2;
                    err -= dx * 2;
                }
                else if (err < (dy - dx) * 2)
                {
                    plot_4bpp(this, x0, y0, color);
                    plot_4bpp(this, x1, y1, color);
                    plot_4bpp(this, x0 + sx, y0, color);
                    plot_4bpp(this, x1 - sx, y1, color);

                    x0 += sx * 2;
                    x1 -= sx * 2;
                    y0 += sy;
                    y1 -= sy;
                }
                else
                {
                    plot_4bpp(this, x0, y0, color);
                    plot_4bpp(this, x1, y1, color);
                    y0 += sy;
                    y1 -= sy;

                    plot_4bpp(this, x0 + sx, y0, color);
                    plot_4bpp(this, x1 - sx, y1, color);
                    x0 += sx * 2;
                    x1 -= sx * 2;
                }
            }
        }

        /* the remaining pixels, from the start of the line */
        for (i = 1; i < (dx + 1) % 4; i++)
        {
            plot_4bpp(this, x0, y0, color);
            x0 += sx;

            err += dy * 2;
            if (err >= 0)
            {
                y0 += sy;
                err -= dx * 2;
            }
        }
    }
    else
    {
        s32 i;
        s16 err = -dy;

        /* steep lines: the same steps with x and y swapped */
        if (dy >= dx * 2)
        {
            s32 j;

            for (j = 0; j < (dy + 1) / 4; j++)
            {
                err += dy * 4;
                if (err < 0)
                {
                    plot_4bpp(this, x0, y0, color);
                    plot_4bpp(this, x1, y1, color);
                    plot_4bpp(this, x0, y0 + sy, color);
                    plot_4bpp(this, x1, y1 - sy, color);
                    y0 += sy * 2;
                    y1 -= sy * 2;
                }
                else if (err < dx * 2)
                {
                    plot_4bpp(this, x0, y0, color);
                    plot_4bpp(this, x1, y1, color);
                    plot_4bpp(this, x0, y0 + sy, color);
                    plot_4bpp(this, x1, y1 - sy, color);

                    y0 += sy * 2;
                    y1 -= sy * 2;
                    x0 += sx;
                    x1 -= sx;
                    err -= dy * 2;
                }
                else
                {
                    plot_4bpp(this, x0, y0, color);
                    plot_4bpp(this, x1, y1, color);
                    x0 += sx;
                    x1 -= sx;

                    plot_4bpp(this, x0, y0 + sy, color);
                    plot_4bpp(this, x1, y1 - sy, color);
                    y0 += sy * 2;
                    y1 -= sy * 2;
                    err -= dy * 2;
                }
            }
        }
        else
        {
            s32 j;

            /* steep, but not very steep: some steps move x */
            for (j = 0; j < (dy + 1) / 4; j++)
            {
                err += dx * 4 - dy * 2;
                if (err >= 0)
                {
                    plot_4bpp(this, x0, y0, color);
                    plot_4bpp(this, x1, y1, color);
                    plot_4bpp(this, x0 + sx, y0 + sy, color);
                    plot_4bpp(this, x1 - sx, y1 - sy, color);

                    x0 += sx * 2;
                    x1 -= sx * 2;
                    y0 += sy * 2;
                    y1 -= sy * 2;
                    err -= dy * 2;
                }
                else if (err < (dy - dx) * 2)
                {
                    plot_4bpp(this, x0, y0, color);
                    plot_4bpp(this, x1, y1, color);
                    plot_4bpp(this, x0, y0 + sy, color);
                    plot_4bpp(this, x1, y1 - sy, color);

                    y0 += sy * 2;
                    y1 -= sy * 2;
                    x0 += sx;
                    x1 -= sx;
                }
                else
                {
                    plot_4bpp(this, x0, y0, color);
                    plot_4bpp(this, x1, y1, color);
                    x0 += sx;
                    x1 -= sx;

                    plot_4bpp(this, x0, y0 + sy, color);
                    plot_4bpp(this, x1, y1 - sy, color);
                    y0 += sy * 2;
                    y1 -= sy * 2;
                }
            }
        }

        /* the remaining pixels, along y from the start */
        for (i = 1; i < (dy + 1) % 4; i++)
        {
            plot_4bpp(this, x0, y0, color);
            y0 += sy;

            err += dx * 2;
            if (err >= 0)
            {
                x0 += sx;
                err -= dy * 2;
            }
        }
    }
}

/* Draws a line from both ends to the middle (Bresenham). Never used. */
void Canvas::draw_line(s16 x0, s16 y0, s16 x1, s16 y1, u8 color)
{
    if (!clip_line(&x0, &y0, &x1, &y1))
        return;

    s16 dx = x1 - x0;
    s16 dy = y1 - y0;

    /* a line of no length draws nothing */
    if (dx == 0 && dy == 0)
        return;

    s16 sx, sy;

    if (dx >= 0)
    {
        sx = 1;
    }
    else
    {
        sx = -1;
        dx = -dx;
    }

    if (dy >= 0)
    {
        sy = 1;
    }
    else
    {
        sy = -1;
        dy = -dy;
    }

    /* mostly along x: a pixel at each end for each step */
    if (dx >= dy)
    {
        s16 err;
        s32 i;

        err = -dx;

        /* each step draws one pixel at each end of the line */
        for (i = 0; i < (dx + 1) / 2; i++)
        {
            plot_4bpp(this, x0, y0, color);
            plot_4bpp(this, x1, y1, color);
            x0 += sx;
            x1 -= sx;

            err += dy * 2;
            if (err >= 0)
            {
                y0 += sy;
                y1 -= sy;
                err -= dx * 2;
            }
        }

        if (!(dx & 1))
            plot_4bpp(this, x0, y0, color);
    }
    else
    {
        s16 err;
        s32 i;

        err = -dy;

        /* steep: the same, with y as the long side */
        for (i = 0; i < (dy + 1) / 2; i++)
        {
            plot_4bpp(this, x0, y0, color);
            plot_4bpp(this, x1, y1, color);
            y0 += sy;
            y1 -= sy;

            err += dx * 2;
            if (err >= 0)
            {
                x0 += sx;
                x1 -= sx;
                err -= dy * 2;
            }
        }

        if (!(dy & 1))
            plot_4bpp(this, x0, y0, color);
    }
}

/* ==========================================================================
 * Filling shapes through a span table
 * ========================================================================== */

/* Takes a line, with its parts above and below the screen cut off, into the span table. */
void Canvas::draw_edge(s16 x0, s16 y0, s16 x1, s16 y1)
{
    if (!this->clip_edge_rows(&x0, &y0, &x1, &y1))
        return;

    s16 ax = x1 - x0;
    s16 ay = y1 - y0;

    /* a point: there is no edge to store */
    if (ax == 0 && ay == 0)
        return;

    s16 sx, sy;

    if (ax >= 0)
    {
        sx = 1;
    }
    else
    {
        sx = -1;
        ax = -ax;
    }

    /* each row of the span table keeps a left and a right number, so rows step by 2 */
    if (ay >= 0)
    {
        sy = 2;
    }
    else
    {
        sy = -2;
        ay = -ay;
    }

    /* mostly along x: each step moves the ends in x */
    if (ax >= ay)
    {
        s16 err;
        s16 *rowA;
        s16 *rowB;
        s32 i;

        err = -ax;
        rowA = spans + y0 * 2;
        rowB = spans + y1 * 2;

        /* each step widens the span of both rows to the x it reaches */
        for (i = 0; i < (ax + 1) / 2; i++)
        {
            if (rowA[0] > x0)
                rowA[0] = x0;
            if (rowA[1] < x0)
                rowA[1] = x0;

            if (rowB[0] > x1)
                rowB[0] = x1;
            if (rowB[1] < x1)
                rowB[1] = x1;

            x0 += sx;
            x1 -= sx;

            /* the error term decides when the rows move on */
            err += ay * 2;
            if (err >= 0)
            {
                rowA += sy;
                rowB -= sy;
                err -= ax * 2;
            }
        }

        if (!(ax & 1))
        {
            if (rowA[0] > x0)
                rowA[0] = x0;
            if (rowA[1] < x0)
                rowA[1] = x0;
        }
    }
    else
    {
        s16 err;
        s16 *rowA;
        s16 *rowB;
        s32 i;

        err = -ay;
        rowA = spans + y0 * 2;
        rowB = spans + y1 * 2;

        /* steep edge: each step moves the rows, and x moves now and then */
        for (i = 0; i < (ay + 1) / 2; i++)
        {
            if (rowA[0] > x0)
                rowA[0] = x0;
            if (rowA[1] < x0)
                rowA[1] = x0;

            if (rowB[0] > x1)
                rowB[0] = x1;
            if (rowB[1] < x1)
                rowB[1] = x1;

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

        if (!(ay & 1))
        {
            if (rowA[0] > x0)
                rowA[0] = x0;
            if (rowA[1] < x0)
                rowA[1] = x0;
        }
    }
}

/* Fills the rows of the span table with a colour. */
void Canvas::fill_spans(u8 color)
{
    s16 *span = spans;
    u8 *line = bitmap;

    for (s32 row = 0; row < SCREEN_HEIGHT; row++, span += 2, line += 128)
    {
        s16 x0 = span[0];
        s16 x1 = span[1];

        /* an empty row has its start after its end, and is skipped */
        if (x0 <= x1)
        {
            if (x0 < 0)
                x0 = 0;
            if (x1 > SCREEN_WIDTH - 1)
                x1 = SCREEN_WIDTH - 1;

            u8 *dst = line + x0 / 2;
            s16 pixels = x1 - x0 + 1;

            /* an odd start: one pixel in the first byte is set on its own */
            if (x0 & 1)
            {
                *dst = (*dst & 0xF) | (color << 4);
                dst++;
                pixels--;
            }

            if (pixels > 1)
            {
                u8 fill = color | (color << 4);

                /* the middle is filled two pixels per byte */
                for (s32 pairs = pixels / 2; pairs != 0; pairs--)
                    *dst++ = fill;
            }

            if (pixels & 1)
                *dst = (*dst & 0xF0) | color;
        }
    }
}

/* ==========================================================================
 * Showing the canvas
 * ========================================================================== */

/* Shows the picture: copies the tiles to VRAM. */
void Canvas::upload_tiles()
{
    REG_IME = 0;
    dma_copy_or_queue(tiles + 0 * CHUNK_SIZE, BG_VRAM + 0 * CHUNK_SIZE + tilesVram, CHUNK_SIZE, 32,
                      DMA_NEXT_VBLANK);
    REG_IME = 1;
    REG_IME = 0;

    dma_copy_or_queue(tiles + 1 * CHUNK_SIZE, BG_VRAM + 1 * CHUNK_SIZE + tilesVram, CHUNK_SIZE, 32,
                      DMA_NEXT_VBLANK);
    REG_IME = 1;
    REG_IME = 0;
    dma_copy_or_queue(tiles + 2 * CHUNK_SIZE, BG_VRAM + 2 * CHUNK_SIZE + tilesVram, CHUNK_SIZE, 32,
                      DMA_NEXT_VBLANK);

    REG_IME = 1;
    REG_IME = 0;
    dma_copy_or_queue(tiles + 3 * CHUNK_SIZE, BG_VRAM + 3 * CHUNK_SIZE + tilesVram, CHUNK_SIZE, 32,
                      DMA_NEXT_VBLANK);
    REG_IME = 1;
}

/* Destructor of a canvas; with bit 0 of flags its memory goes too. */
Canvas::~Canvas()
{
    REG_IME = 0;
    dma_cancel_request(BG_VRAM + 0 * CHUNK_SIZE + tilesVram);
    REG_IME = 1;
    REG_IME = 0;
    dma_cancel_request(BG_VRAM + 1 * CHUNK_SIZE + tilesVram);
    REG_IME = 1;
    REG_IME = 0;

    dma_cancel_request(BG_VRAM + 2 * CHUNK_SIZE + tilesVram);
    REG_IME = 1;
    REG_IME = 0;
    dma_cancel_request(BG_VRAM + 3 * CHUNK_SIZE + tilesVram);
    REG_IME = 1;

    delete[] (u8 *)clearSpans;
    delete[] (u8 *)makeTiles;
    delete[] spans;
    delete[] bitmap;
}

/* Writes the tile map that shows the tiles one after the other. The tiles' own memory is used to build
 * it. */
void Canvas::upload_map()
{
    u16 *dst = (u16 *)tiles;

    for (s32 i = 0; i < 32 * 20; i++)
    {
        *dst = (((tilesVram & 0x7FFF) >> 5) + i) | TILEMAP_PALETTE(15);
        dst++;
    }

    dma_copy_or_queue(tiles, BG_VRAM + mapVram, 32 * 20 * sizeof(u16), 32, DMA_NEXT_VBLANK);
}

/* ==========================================================================
 * Triangles, quads and the bitmap
 * ========================================================================== */

/* Fills a triangle, with the same rule for its back. */
void Canvas::draw_triangle(s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, u8 color, bool cull)
{
    if (cull)
    {
        s16 dx1 = x1 - x0;
        s16 dx2 = x2 - x1;
        s16 dy1 = y1 - y0;
        s16 dy2 = y2 - y1;

        if (dx1 * dy2 - dy1 * dx2 < 0)
            return;
    }

    clearSpans(spans);
    draw_edge(x0, y0, x1, y1);
    draw_edge(x1, y1, x2, y2);
    draw_edge(x2, y2, x0, y0);
    fill_spans(color);
}

/* Fills the quad 0-1-3-2. With cull set, nothing is drawn when it shows its back. */
void Canvas::draw_quad(s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, s16 x3, s16 y3, u8 color, bool cull)
{
    if (cull)
    {
        s16 dx1 = x1 - x0;
        s16 dx2 = x2 - x1;
        s16 dy1 = y1 - y0;
        s16 dy2 = y2 - y1;

        if (dx1 * dy2 - dy1 * dx2 < 0)
            return;
    }

    clearSpans(spans);
    draw_edge(x0, y0, x1, y1);
    draw_edge(x1, y1, x3, y3);
    draw_edge(x3, y3, x2, y2);
    draw_edge(x2, y2, x0, y0);
    fill_spans(color);
}

/* Turns the bitmap into tiles. */
void Canvas::make_tiles()
{
    makeTiles(bitmap, tiles, bitmap);
}

/* Fills the bitmap with one colour. */
void Canvas::fill(u32 value)
{
    value = (value << 4) | value | (value << 8) | (value << 12) | (value << 16) | (value << 20) |
            (value << 24) | (value << 28);
    CpuFastFill(value, bitmap, CANVAS_TILES_SIZE);
}
