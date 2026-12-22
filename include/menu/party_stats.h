#ifndef GUARD_MENU_PARTY_STATS_H
#define GUARD_MENU_PARTY_STATS_H

#include "global.h"

struct OamAttrs;
struct ObjList;
struct ScreenView;
struct StatsCtx;
struct ViewOwner;
struct WindowObj;

/* Party stats screen: tweens, window waves, stat numbers, OAM sprite helpers, and opening of party menus. */

u32 screen_wave_frame(struct ScreenView *screen);
/* Old-style definition: callers pass the arguments as full words. */
void tween_move_to(struct ScreenView *screen, s32 index, u32 mode, u32 relative, s32 x, s32 y, s32 speed);
u8 tween_step(struct ScreenView *screen, u8 index);
void tween_save_sprite_state(struct ScreenView *screen);
void screen_view_update(struct ViewOwner *owner);
void tilemap_fill_block(void *unused, u16 *map, s32 x, s32 y, s32 w, s32 h, u16 start, u8 mode);
u32 vram_addr_to_tile_num(u32 unused, u32 addr);
void release_obj_slots(struct StatsCtx *ctx);
void update_sprite_obj(struct StatsCtx *ctx);
u32 stub_return_0(struct ObjList *list);
void set_tween_anim(struct StatsCtx *ctx, u8 tweenIndex, u32 animId, s32 cell);
void ensure_tween_sprite(struct StatsCtx *ctx, u8 idx, s32 spriteId);
u32 unpack_queue_empty(void);
void stats_tween_create_sprite(struct StatsCtx *stats, u8 index, s32 resourceId);
u8 stats_sub_obj_busy(struct StatsCtx *ctx);
void start_sub_obj(struct StatsCtx *ctx);
void start_sub_obj_display(struct StatsCtx *ctx);
void window_v_shadow_set(void *unused, s16 value, u8 index);
u16 *draw_bro_levels(void *unused, u16 *oam);
void window_irq_callback(void);
struct WindowObj *window_child_init(struct WindowObj *window, u8 kind, u8 *data);
u16 *draw_decimal_sprites(u32 flags, u32 value, u16 *oam, u32 x, u32 y, u32 width, u32 palette, u32 spacing);
u8 draw_number_tiles(u8 flags, s32 value, struct OamAttrs *oam, u16 x, u16 y, u16 width);
u16 *text_sprites_b(u16 *oam, u8 hours, u8 minutes, u16 value);
u16 *draw_member_status(u16 *oam, u8 member0Active, u8 member1Active);
u16 *draw_two_values(u16 *oam, u8 first, u8 second, u8 onlyFirst);
u16 *draw_stat(u16 *oam, u8 member, u8 stat);
u16 *draw_party_stats(u16 *oam, u8 bro, u8 prevGear, u8 gear, u8 forceDraw);
u16 *draw_party_stats_2(u16 *oam, u8 member, u8 prevRow, u8 row, u8 force);
u16 *draw_markers(u16 *oam, u8 prev, u8 cur);
void refresh_hud_tiles(u8 *ctx);
u16 *draw_sprite(u16 *oam, s32 x, s32 y, s32 mode, s32 shape, s32 size, s32 tile, s32 prio, s32 palette,
                 s32 flipH, s32 flipV);
u16 *oam_write_attrs(u16 *oam, u16 y, u8 affineMode, u8 objMode, u8 mosaic, u8 is8bpp, u8 shape, u16 x,
                     u8 matrixOrFlip, u8 size, u16 tile, u8 priority, u8 palette);
void create_menu_object(u32 slot, u32 flag);

#endif /* GUARD_MENU_PARTY_STATS_H */
