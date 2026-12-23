#ifndef GUARD_MARIO_BROS_ROLLER_H
#define GUARD_MARIO_BROS_ROLLER_H

#include "global.h"

void mb_roller_init(void);
void mb_roller_clear_cells(void);
void mb_roller_tick(void);
void mb_draw_roller_stage_row(s32 x, s32 y);
void mb_draw_figure_icon(s32 x, s32 y, u8 image, s32 palette, u8 oamIndex);
void mb_timers_decay(void);
void mb_draw_roller_frames(void);
void mb_draw_symbol_row_10(s32 x);
void mb_draw_symbol_row_8(s32 x);
void mb_roller_count_inc(void);
void mb_draw_roller_panel(s32 x, u8 view);
void mb_noop_stub(void);
void mb_draw_figures_and_effects(void);

#endif /* GUARD_MARIO_BROS_ROLLER_H */
