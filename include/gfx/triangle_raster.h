#ifndef GUARD_GFX_TRIANGLE_RASTER_H
#define GUARD_GFX_TRIANGLE_RASTER_H

#include "global.h"

struct CullFlag
{
    u8 enabled;
} __attribute__((packed));

struct Canvas;

/* Filled triangles and quads on a canvas (struct Canvas), and how it gets onto the screen. */

void canvas_draw_edge(struct Canvas *canvas, s16 x0, s16 y0, s16 x1, s16 y1);
void canvas_fill_spans(struct Canvas *canvas, u8 color);
void canvas_upload_tiles(struct Canvas *canvas);
void canvas_fill(struct Canvas *canvas, u32 value);
void canvas_make_tiles(struct Canvas *canvas);
void canvas_draw_quad(struct Canvas *canvas, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, s16 x3, s16 y3,
                      u8 color, struct CullFlag cull);
void canvas_draw_triangle(struct Canvas *canvas, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, u8 color,
                          struct CullFlag cull);
void canvas_upload_map(struct Canvas *canvas);
void canvas_destroy(struct Canvas *canvas, u32 flags);

#endif /* GUARD_GFX_TRIANGLE_RASTER_H */
