#ifndef GUARD_MENU_PAUSE_MENU_VIEW_H
#define GUARD_MENU_PAUSE_MENU_VIEW_H

#include "global.h"

struct PauseMenu;
struct Task;

u32 pause_title_wave_step(struct PauseMenu *menu);
/* Old-style definition: callers pass the arguments as full words. */
void tween_move_to(struct PauseMenu *menu, u8 index, u32 mode, u32 relative, s32 x, s32 y, s16 speed);
u8 tween_step(struct PauseMenu *menu, u8 index);
void tween_save_sprite_state(struct PauseMenu *menu);
void pause_menu_draw(struct Task *task);
void tilemap_fill_block(void *unused, u16 *map, s32 x, s32 y, s32 w, s32 h, u16 start, u8 mode);
u32 vram_addr_to_tile_num(u32 unused, u32 addr);
void pause_cursor_hide(struct PauseMenu *menu);
void pause_cursor_show(struct PauseMenu *menu);
u8 pause_menu_return_0(struct PauseMenu *menu);
void tween_set_anim(struct PauseMenu *menu, u8 tweenIndex, u32 animId, s32 cell);
void tween_set_sprite(struct PauseMenu *menu, u8 idx, s32 spriteId);
bool unpack_queue_empty(void);
void tween_create_sprite(struct PauseMenu *menu, u8 index, s32 resourceId);
bool pause_fade_busy(struct PauseMenu *menu);
void pause_fade_out(struct PauseMenu *menu);
void pause_fade_in(struct PauseMenu *menu);
void window_v_follow(void *unused, s16 value, u8 index);
u16 *draw_bro_levels(struct PauseMenu *menu, u16 *oam);
void pause_circle_window_vblank(void);
struct PauseMenu *pause_menu_view_init(struct PauseMenu *menu, u8 kind, const u8 *tag);

#endif /* GUARD_MENU_PAUSE_MENU_VIEW_H */
