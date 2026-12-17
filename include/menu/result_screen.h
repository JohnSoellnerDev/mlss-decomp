#ifndef GUARD_MENU_RESULT_SCREEN_H
#define GUARD_MENU_RESULT_SCREEN_H

#include "global.h"
#include "stack_arg.h"

struct Chance;
struct DisplayEntry;
struct Figure;
struct Owner;
struct StateOwner;

/* Battle result screen: EXP and coin tally, level-up stat screen and the hero entry panel. */

void state_heroes_walk_to_end(struct StateOwner *owner);
void state_draw_rows(struct Owner *owner);
struct DisplayEntry *create_display_entry(void *data, u32 value, u32 stat, u32 mode, HalfArg s0, HalfArg s1, HalfArg s2, HalfArg s3, u32 s4, u32 s5, u32 s6, u32 s7, s32 width);
void state_display_entry_draw(struct DisplayEntry *entry);
void state_create_display_entries(struct Owner *owner);
void obj_apply_world_mode(struct Figure *fig);
void state_result_wait_confirm(struct Owner *owner);
void state_assign_figure(struct Owner *owner);
void state_show_hero_label(struct Owner *owner);
void state_figure_jump_start(struct Owner *owner);
void task_countdown_digits(struct Owner *obj);
void state_digits_slide(struct Owner *obj);
void state_figure_land(struct Owner *owner);
void state_tally_hero_stats(struct Owner *owner);
void state_slide_back(struct Owner *owner);
void state_create_result_entries(struct Owner *owner);
void task_draw_sprite_row(struct Owner *owner);
void state_hero_entry_timeline(struct Owner *owner);
void state_scroll_entry_to_focus(struct Owner *owner);
void state_select_pose(struct Owner *owner);
void hero_panel_digits(u8 *digits, u32 heroCtx, u8 *tblA, u8 *tblB, u32 pose, s32 hero);
void state_show_hero_panel(struct Owner *owner);
u32 draw_digit_cycle(struct Owner *owner, s32 framesPerDigit);
void state_digit_input_wait(struct Owner *owner);
void state_draw_value_step(struct Owner *owner);
void state_add_points_to_hero(struct Owner *owner);
void state_entry_countdown(struct Owner *owner);
void state_hero_select_confirm(struct Owner *owner);
void state_init_map_tiles(struct Owner *owner);
void state_toggle_map_tiles(struct Owner *owner);
void state_move_to_target(struct Owner *owner);
void state_draw_pose_digits(struct Owner *owner);
void state_build_hero_sprites(struct Owner *owner);
void state_orbit_sprites(struct Owner *owner);
void state_apply_hero_stats(struct Owner *owner);
void state_menu_open_wait(struct Owner *owner);
void set_text_ptrs(u32 entry);
u32 next_text_id(void);
u8 world_list_idle(void);
void symbol_add(s32 icon, s32 amount);
void oam_add_status_icons(void);
void state_marker_show(struct Owner *owner);
void state_marker_reset(struct Owner *owner);
void state_marker_place_hero(struct Owner *owner);
void state_marker_text_place(struct Owner *owner);
void state_marker_gfx_place(struct Owner *owner);
void state_hero_anim_notify(struct Owner *owner);
void state_hero_anim_when_active(struct Owner *owner);
void state_heroes_anim_stop(struct Owner *owner);
void state_menu_build(struct Owner *owner);
void state_menu_slide_in(struct Owner *owner);
void state_menu_alloc_scene(struct Owner *owner);
void state_menu_scroll_wait(struct Owner *owner);
void menu_init_clear(void);
void state_clear_menu_flag_and_end(struct Owner *owner);
void state_menu_scroll_stop(struct Owner *owner);
void state_menu_scroll_begin(struct Owner *owner);
void state_menu_clear_vram(struct Owner *owner);
void state_wait_menu_clear(struct Owner *owner);
void menu_open_setup(void);
void state_hero_sprite_check(struct Owner *owner);
void state_hero_anim_then_notify(struct Owner *owner);
void state_marker_reset_then_anim(struct Owner *owner);
void state_marker_reset_then_text(struct Owner *owner);
void state_queue_texts(struct Owner *owner);
void add_random_symbol_200(void);
void chance_add_symbol(struct Chance *chance, s32 bonus, s32 sure);
void copy_obj_mode_to_world(struct Owner *owner);
void set_world_mode_byte(u8 mode);
void state_sprite_park(struct Owner *owner);
void state_wait_obj_active(struct Owner *owner);
void state_pose_draw_free(struct Owner *owner);
void state_fx_step_counter(struct Owner *owner);
void state_obj_anim_5_when_active(struct Owner *owner);
void state_map_copy_and_list(struct Owner *owner);
void draw_obj_at_xy(struct Owner *owner);
void state_spawn_list_entry(struct Owner *owner);
void draw_entry_flags(struct Owner *owner);
void state_load_record_when_free(struct Owner *owner);
void state_clear_hero_flags(struct Owner *owner);
void state_effect_mode_2(struct Owner *owner);
void state_effect_release(struct Owner *owner);
void state_wait_menu_ready(struct Owner *owner);
void state_countdown_then_clear(struct Owner *owner);
void state_active_obj_release(struct Owner *owner);
void state_obj_release_when_free(struct Owner *owner);
void state_stop_menu_obj(struct Owner *owner);
void state_free_saved_list(struct Owner *owner);
void state_menu_open_active(struct Owner *owner);
void state_show_figs(struct Owner *owner);
void state_fig_active_call(struct Owner *owner);
void state_call_active_callback(struct Owner *owner);
void state_call_saved_if_flag(struct Owner *owner);
void state_obj_wait_then_select(struct Owner *owner);
void state_restore_saved_when_flag(struct Owner *owner);
void state_place_sprite_at_obj(struct Owner *owner);
void state_select_by_status(struct Owner *owner);
void state_wait_result_then_close(struct Owner *owner);
void state_cursor_anim_step(struct Owner *owner);
void state_wait_free_then_2199(struct Owner *owner);
void state_scroll_clamp_then_finish(struct Owner *owner);
void state_wait_then_clear(struct Owner *owner);

#endif /* GUARD_MENU_RESULT_SCREEN_H */
