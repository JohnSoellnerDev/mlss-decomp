#ifndef GUARD_EFFECT_LINE_WINDOW_H
#define GUARD_EFFECT_LINE_WINDOW_H

#include "global.h"

struct Vec2;

/* The tables of window edges, which start filled with -1: no edge crosses this line so far */
#define NO_EDGE 0xFF

void line_window_stop(void);
void line_window_vblank(void);
void line_window_draw_polygon(struct Vec2 *points, s32 count);
void line_window_draw_ellipse(s32 cx, s32 cy, s32 radiusX, s32 radiusY);
bool line_window_start(s32 dmaChannel, u32 layers);
void line_scroll_fill_wave(s32 phase, s32 lines, s32 start, s32 amp, s32 freq);
void line_scroll_stop(void);
void line_scroll_start(s32 first, s32 last);
void line_scroll_vblank(void);
void free_engine_block(void);
void load_engine_block(void);

#endif /* GUARD_EFFECT_LINE_WINDOW_H */
