#ifndef GUARD_BATTLE_BATTLE_SCREEN_H
#define GUARD_BATTLE_BATTLE_SCREEN_H

#include "global.h"

void shadow_upload_tiles(void);
void place_layer_tile(s32 x, s32 y, s32 z, u32 layer, u32 slot);
void layer_tile_find_free_palettes(void);
bool battle_fade_running(void);
void battle_fade_in(u32 arg);
void battle_clear_bg_vram(void);
bool battle_setup_busy(void);
void battle_fill_palettes(void);
s32 jump_solve_speed(s32 *outVx, s32 *outVy, s32 startX, s32 startY, s32 endX, s32 endY, s32 topY,
                     s32 gravity);
void tile_draw_rle_rows(u32 *dst, s32 pitch, s32 h, unsigned int x0, s32 row, const u32 *pixels, u8 *data);
u8 *tile_rect_fill_load(u8 *buf);
u8 *tile_shape_routines_load(u8 *buf);

#endif /* GUARD_BATTLE_BATTLE_SCREEN_H */
