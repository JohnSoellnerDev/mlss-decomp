#ifndef GUARD_MENU_PARTY_STATS_H
#define GUARD_MENU_PARTY_STATS_H

#include "global.h"

struct OamAttrs;
struct PauseMenu;

/* Party stats screen: tweens, window waves, stat numbers, OAM sprite helpers, and opening of party menus. */

u32 pause_title_wave_step(struct PauseMenu *screen);
/* Old-style definition: callers pass the arguments as full words. */
void tween_move_to(struct PauseMenu *screen, u8 index, u32 mode, u32 relative, s32 x, s32 y, s32 speedArg);
u8 tween_step(struct PauseMenu *screen, u8 index);
void tween_save_sprite_state(struct PauseMenu *screen);
void pause_menu_draw(struct Task *task);
void tilemap_fill_block(void *unused, u16 *map, s32 x, s32 y, s32 w, s32 h, u16 start, u8 mode);
u32 vram_addr_to_tile_num(u32 unused, u32 addr);
void pause_cursor_hide(struct PauseMenu *ctx);
void pause_cursor_show(struct PauseMenu *ctx);
u8 pause_menu_return_0(struct PauseMenu *screen);
void tween_set_anim(struct PauseMenu *ctx, u8 tweenIndex, u32 animId, s32 cell);
void tween_set_sprite(struct PauseMenu *ctx, u8 idx, s32 spriteId);
u32 unpack_queue_empty(void);
void tween_create_sprite(struct PauseMenu *stats, u8 index, s32 resourceId);
u8 pause_fade_busy(struct PauseMenu *ctx);
void pause_fade_out(struct PauseMenu *ctx);
void pause_fade_in(struct PauseMenu *ctx);
void window_v_follow(void *unused, s16 value, u8 index);
u16 *draw_bro_levels(struct PauseMenu *screen, u16 *oam);
void pause_circle_window_vblank(void);
struct PauseMenu *pause_menu_view_init(struct PauseMenu *window, u8 kind, const u8 *tag);
u16 *draw_number_sprites(u32 flags, u32 value, u16 *oam, u32 x, u32 y, u32 width, u32 palette, u32 spacing);
u8 draw_number_attrs(u8 flags, s32 value, struct OamAttrs *oam, u16 x, u16 y, u16 width);
u16 *draw_coins_and_time(u16 *oam, u8 hours, u8 minutes, u16 value);
u16 *draw_file_portraits(u16 *oam, u8 member0Active, u8 member1Active);
u16 *draw_file_levels(u16 *oam, u8 first, u8 second, u8 onlyFirst);
u16 *draw_raised_stat(u16 *oam, u8 member, u8 stat);
u16 *draw_pants_stats(u16 *oam, u8 bro, u8 prevGear, u8 gear, u8 forceDraw);
u16 *draw_badge_stats(u16 *oam, u8 member, u8 prevRow, u8 row, u8 force);
u16 *draw_gear_effects(u16 *oam, u8 prev, u8 cur);
void label_tiles_unpack(u8 *ctx);
u16 *draw_sprite(u16 *oam, s16 x, s16 y, u8 mode, u8 shape, u8 size, u16 tile, u8 prio, u8 palette, u8 flipH,
                 u8 flipV);
u16 *oam_write_attrs(u16 *oam, u16 y, u8 affineMode, u8 objMode, u8 mosaic, u8 is8bpp, u8 shape, u16 x,
                     u8 matrixOrFlip, u8 size, u16 tile, u8 priority, u8 palette);
void menu_open(u32 slot, u32 flag);

#endif /* GUARD_MENU_PARTY_STATS_H */
