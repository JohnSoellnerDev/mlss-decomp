#ifndef GUARD_GFX_LINE_DRAW_H
#define GUARD_GFX_LINE_DRAW_H

#include "global.h"

struct Canvas;

/* Lines on a canvas (struct Canvas). */

u8 canvas_clip_line(struct Canvas *canvas, s16 *x0, s16 *y0, s16 *x1, s16 *y1);
void canvas_draw_line_double_step(struct Canvas *canvas, s16 x0, s16 y0, s16 x1, s16 y1, u8 color);
void canvas_draw_line(struct Canvas *canvas, s32 x0, s32 y0, s32 x1, s32 y1, u32 color);

#endif /* GUARD_GFX_LINE_DRAW_H */
