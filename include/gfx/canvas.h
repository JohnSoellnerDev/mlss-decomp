#ifndef GUARD_GFX_CANVAS_H
#define GUARD_GFX_CANVAS_H

#include "global.h"
#include "struct/stack_arg.h"

struct Canvas;

struct Canvas *canvas_init(struct Canvas *canvas, u16 tilesVram, u16 mapVram, u8 palette);

bool canvas_clip_line(struct Canvas *canvas, s16 *x0, s16 *y0, s16 *x1, s16 *y1);
void canvas_draw_line_double_step(struct Canvas *canvas, s16 x0, s16 y0, s16 x1, s16 y1, u8 color);
void canvas_draw_line(struct Canvas *canvas, s32 x0, s32 y0, s32 x1, s32 y1, u32 color);

void canvas_draw_edge(struct Canvas *canvas, s16 x0, s16 y0, s16 x1, s16 y1);
void canvas_fill_spans(struct Canvas *canvas, u8 color);
void canvas_upload_tiles(struct Canvas *canvas);
void canvas_fill(struct Canvas *canvas, u32 value);
void canvas_make_tiles(struct Canvas *canvas);
void canvas_draw_quad(struct Canvas *canvas, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, s16 x3, s16 y3,
                      u8 color, ByteArg cull);
void canvas_draw_triangle(struct Canvas *canvas, s16 x0, s16 y0, s16 x1, s16 y1, s16 x2, s16 y2, u8 color,
                          ByteArg cull);

/* The same two for calls whose flag is a constant (see struct/stack_arg.h) */
#define CANVAS_DRAW_QUAD_CONST \
    ((void (*)(struct Canvas *, s16, s16, s16, s16, s16, s16, s16, s16, u8, SlotFlagArg))canvas_draw_quad)
#define CANVAS_DRAW_TRIANGLE_CONST \
    ((void (*)(struct Canvas *, s16, s16, s16, s16, s16, s16, u8, SlotFlagArg))canvas_draw_triangle)

void canvas_upload_map(struct Canvas *canvas);
void canvas_destroy(struct Canvas *canvas, u32 flags);

#endif /* GUARD_GFX_CANVAS_H */
