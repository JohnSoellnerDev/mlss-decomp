#ifndef GUARD_GFX_LINE_DRAW_H
#define GUARD_GFX_LINE_DRAW_H

#include "global.h"

/* Clips and draws lines into an object's 4bpp bitmap. */

u8 canvas_clip_line(void *obj, s16 *x0, s16 *y0, s16 *x1, s16 *y1);
void canvas_draw_line_double_step(u8 **bitmap, s16 x0, s16 y0, s16 x1, s16 y1, u8 color);
void canvas_draw_line(u8 **obj, s32 x0, s32 y0, s32 x1, s32 y1, u32 color);

#endif /* GUARD_GFX_LINE_DRAW_H */
