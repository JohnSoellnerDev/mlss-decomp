#ifndef GUARD_MARIO_BROS_RESULT_DRAW_H
#define GUARD_MARIO_BROS_RESULT_DRAW_H

#include "global.h"

void mb_result_init(void);
void mb_result_draw_coins(void);
void mb_result_flash_coins(void);
void mb_result_draw_winner(s32 x, s32 y);
void mb_draw_face(s32 x, s32 y, u8 image, s32 palette, u8 oamIndex);
void mb_result_scroll_home(void);
void mb_draw_box(u16 *map, u8 columns, u8 rows, u8 palette);
void mb_result_draw_boxes(void);
void mb_result_draw_press_start(s32 x);
void mb_result_draw_try_again(s32 x);
void mb_result_count_win(void);
void mb_result_draw_table(s32 x, u8 view);
void mb_result_nop(void);
void mb_draw_field(void);

#endif /* GUARD_MARIO_BROS_RESULT_DRAW_H */
