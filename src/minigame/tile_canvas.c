/* A canvas of tiles on a background: lines, dots, rectangles and triangles. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "math/vec3_lerp.h"
#include "minigame/dialog_window.h"
#include "minigame/tile_canvas.h"
#include "struct/dialog_window.h"
#include "struct/vec.h"
#include "system/dma_queue.h"
#include "system/heap.h"
#include "system/ram_routines.h"

extern u8 span_fill_rows[];
extern u8 span_extents_line[];
extern u8 span_clear_rows[];
extern u8 dot2x2_4bpp_clip[];
extern u8 pixel_4bpp_clip[];
extern u8 dot3x3_4bpp_clip[];
extern u8 line_3px_4bpp[];
extern u8 line_1px_4bpp[];

/* A drawing routine in the canvas' RAM copy of the code */
#define CANVAS_ROUTINE(type, canvas, routine) \
    ((type)((canvas)->code + ((u8 *)(routine) - tile_canvas_routines)))

/* Fills the polygon whose edges have been added, when the canvas has a row buffer. */
void tile_canvas_fill_spans(struct TileCanvas *canvas, u16 color)
{
    if (canvas->hasSpans)
    {
        CANVAS_ROUTINE(void (*)(u32 *, u32 *, u32), canvas, span_fill_rows)(canvas->tiles, canvas->spans,
                                                                            color);
    }
}

/* Adds the edges of a triangle to the rows to fill. corners has four entries, the last is the first again. */
void tile_canvas_add_triangle(struct TileCanvas *canvas, const struct Vec2 *corners)
{
    if (canvas->hasSpans)
    {
        CANVAS_ROUTINE(void (*)(u32 *, const struct Vec2 *), canvas, span_extents_line)(canvas->spans,
                                                                                        &corners[0]);
        CANVAS_ROUTINE(void (*)(u32 *, const struct Vec2 *), canvas, span_extents_line)(canvas->spans,
                                                                                        &corners[1]);
        CANVAS_ROUTINE(void (*)(u32 *, const struct Vec2 *), canvas, span_extents_line)(canvas->spans,
                                                                                        &corners[2]);
    }
}

/* Empties the rows to fill: each starts at 10000 and ends at -10000. */
void tile_canvas_clear_spans(struct TileCanvas *canvas)
{
    if (canvas->hasSpans)
        CANVAS_ROUTINE(void (*)(u32 *, u32, s32), canvas, span_clear_rows)(canvas->spans, 10000, -10000);
}

/* Sets a color of the canvas' palette. */
void tile_canvas_set_color(struct TileCanvas *canvas, u32 index, u16 red, u16 green, u16 blue)
{
    canvas->palette[index] = red | (green << 5) | (blue << 10);
}

/* Fills the canvas' palette with 16 steps from black to the given color. */
void tile_canvas_ramp_palette(struct TileCanvas *canvas, u16 red, u16 green, u16 blue)
{
    u16 colors[16];
    s32 i;

    for (i = 0; i < 16; i++)
    {
        colors[i] =
            lerp_step(0, red, 16, i) | (lerp_step(0, green, 16, i) << 5) | (lerp_step(0, blue, 16, i) << 10);
    }

    CpuFastCopy(colors, canvas->palette, PALETTE_SIZE);
}

/* Draws a line of one pixel between two points. */
void tile_canvas_draw_line(struct TileCanvas *canvas, const struct Vec2 *line, u16 color)
{
    CANVAS_ROUTINE(void (*)(u32 *, const struct Vec2 *, u32), canvas, line_1px_4bpp)(canvas->tiles, line,
                                                                                     color);
}

/* Draws a line of three pixels between two points. */
void tile_canvas_draw_thick_line(struct TileCanvas *canvas, const struct Vec2 *line, u16 color)
{
    CANVAS_ROUTINE(void (*)(u32 *, const struct Vec2 *, u32), canvas, line_3px_4bpp)(canvas->tiles, line,
                                                                                     color);
}

/* Draws a dot of 2x2 pixels. */
void tile_canvas_draw_dot2(struct TileCanvas *canvas, u32 x, u32 y, u16 color)
{
    CANVAS_ROUTINE(void (*)(u32 *, u32, u32, u32), canvas, dot2x2_4bpp_clip)(canvas->tiles, x, y, color);
}

void tile_canvas_draw_pixel(struct TileCanvas *canvas, u32 x, u32 y, u16 color)
{
    CANVAS_ROUTINE(void (*)(u32 *, u32, u32, u32), canvas, pixel_4bpp_clip)(canvas->tiles, x, y, color);
}

/* Draws a dot of 3x3 pixels. */
void tile_canvas_draw_dot3(struct TileCanvas *canvas, u32 x, u32 y, u16 color)
{
    CANVAS_ROUTINE(void (*)(u32 *, u32, u32, u32), canvas, dot3x3_4bpp_clip)(canvas->tiles, x, y, color);
}

/* Fills a rectangle. */
void tile_canvas_fill_rect(struct TileCanvas *canvas, const s32 *rect, u16 color)
{
    CANVAS_ROUTINE(void (*)(u32 *, const s32 *, u32), canvas, fill_rect_4bpp_clip)(canvas->tiles, rect,
                                                                                   color);
}

void tile_canvas_clear(struct TileCanvas *canvas)
{
    CpuFastFill(0, canvas->tiles, CANVAS_SIZE);
}

/* The canvas' tiles go to VRAM, and its scroll position to the layer. */
void tile_canvas_upload(struct TileCanvas *canvas)
{
    dma_copy_or_queue(canvas->tiles, canvas->charBase, CANVAS_SIZE, 32, DMA_NEXT_VBLANK);
    *canvas->hofs = canvas->scrollX;
    *canvas->vofs = canvas->scrollY;
}

void tile_canvas_scroll(struct TileCanvas *canvas, s32 scrollX, s32 scrollY)
{
    canvas->scrollX = scrollX;
    canvas->scrollY = scrollY;
}

void tile_canvas_destroy(struct TileCanvas *canvas, u32 flag)
{
    heap_free(canvas->codeBlock);
    if (canvas->spansBlock != NULL)
        heap_free(canvas->spansBlock);

    heap_free(canvas->tilesBlock);
    if ((flag & 1) != 0)
        heap_delete(canvas);
}
