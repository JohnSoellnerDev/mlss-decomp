#ifndef GUARD_MENU_RESULT_SCREEN_H
#define GUARD_MENU_RESULT_SCREEN_H

#include "global.h"
#include "stack_arg.h"

struct Chance;
struct DisplayEntry;
struct Figure;
struct ResultOwner;
struct StateOwner;

/* Battle result screen: EXP and coin tally, level-up stat screen and the hero entry panel. */

void state_heroes_walk_to_end(struct StateOwner *owner);
void state_draw_rows(struct ResultOwner *owner);
struct DisplayEntry *create_display_entry(void *data, u32 value, u32 stat, u32 mode, HalfArg s0, HalfArg s1,
                                          HalfArg s2, HalfArg s3, u32 s4, u32 s5, u32 s6, u32 s7, s32 width);
void state_display_entry_draw(struct DisplayEntry *entry);
void state_create_display_entries(struct ResultOwner *owner);
void obj_apply_world_mode(struct ActorPart *fig);
void state_result_wait_confirm(struct ResultOwner *owner);
void state_assign_figure(struct ResultOwner *owner);
void state_show_hero_label(struct ResultOwner *owner);
void state_figure_jump_start(struct ResultOwner *owner);
void task_countdown_digits(struct ResultOwner *obj);
void state_digits_slide(struct ResultOwner *obj);
void state_figure_land(struct ResultOwner *owner);
void state_tally_hero_stats(struct ResultOwner *owner);
void state_slide_back(struct ResultOwner *owner);
void state_create_result_entries(struct ResultOwner *owner);
void task_draw_sprite_row(struct ResultOwner *owner);
void state_hero_entry_timeline(struct ResultOwner *owner);
void state_scroll_entry_to_focus(struct ResultOwner *owner);
void state_select_pose(struct ResultOwner *owner);
void hero_panel_digits(u8 *digits, u32 heroCtx, u8 *tblA, u8 *tblB, u32 pose, s32 hero);
void state_show_hero_panel(struct ResultOwner *owner);
u32 draw_digit_cycle(struct ResultOwner *owner, s32 framesPerDigit);
void state_digit_input_wait(struct ResultOwner *owner);
void state_draw_value_step(struct ResultOwner *owner);
void state_add_points_to_hero(struct ResultOwner *owner);
void state_entry_countdown(struct ResultOwner *owner);
void state_hero_select_confirm(struct ResultOwner *owner);
void state_init_map_tiles(struct ResultOwner *owner);
void state_toggle_map_tiles(struct ResultOwner *owner);
void state_move_to_target(struct ResultOwner *owner);
void state_draw_pose_digits(struct ResultOwner *owner);
void state_build_hero_sprites(struct ResultOwner *owner);
void state_orbit_sprites(struct ResultOwner *owner);
void state_apply_hero_stats(struct ResultOwner *owner);
void state_menu_open_wait(struct ResultOwner *owner);
void set_text_ptrs(u32 entry);
u32 next_text_id(void);
u8 world_list_idle(void);
void symbol_add(s32 icon, s32 amount);
void oam_add_status_icons(void);
void state_marker_show(struct ResultOwner *owner);
void state_marker_reset(struct ResultOwner *owner);
void state_marker_place_hero(struct ResultOwner *owner);
void state_marker_text_place(struct ResultOwner *owner);
void state_marker_gfx_place(struct ResultOwner *owner);
void state_hero_anim_notify(struct ResultOwner *owner);
void state_hero_anim_when_active(struct ResultOwner *owner);
void state_heroes_anim_stop(struct ResultOwner *owner);
void state_menu_build(struct ResultOwner *owner);
void state_menu_slide_in(struct ResultOwner *owner);
void state_menu_alloc_scene(struct ResultOwner *owner);
void state_menu_scroll_wait(struct ResultOwner *owner);
void menu_init_clear(void);
void state_clear_menu_flag_and_end(struct ResultOwner *owner);
void state_menu_scroll_stop(struct ResultOwner *owner);
void state_menu_scroll_begin(struct ResultOwner *owner);
void state_menu_clear_vram(struct ResultOwner *owner);
void state_wait_menu_clear(struct ResultOwner *owner);
void menu_open_setup(void);
void state_hero_sprite_check(struct ResultOwner *owner);
void state_hero_anim_then_notify(struct ResultOwner *owner);
void state_marker_reset_then_anim(struct ResultOwner *owner);
void state_marker_reset_then_text(struct ResultOwner *owner);
void state_queue_texts(struct ResultOwner *owner);
void add_random_symbol_200(void);
void chance_add_symbol(struct Chance *chance, s32 bonus, s32 sure);
void copy_obj_mode_to_world(struct ResultOwner *owner);
void set_world_mode_byte(u8 mode);
void state_sprite_park(struct ResultOwner *owner);
void state_wait_obj_active(struct ResultOwner *owner);
void state_pose_draw_free(struct ResultOwner *owner);
void state_fx_step_counter(struct ResultOwner *owner);
void state_obj_anim_5_when_active(struct ResultOwner *owner);
void state_map_copy_and_list(struct ResultOwner *owner);
void draw_obj_at_xy(struct ResultOwner *owner);
void state_spawn_list_entry(struct ResultOwner *owner);
void draw_entry_flags(struct ResultOwner *owner);
void state_load_record_when_free(struct ResultOwner *owner);
void state_clear_hero_flags(struct ResultOwner *owner);
void state_effect_mode_2(struct ResultOwner *owner);
void state_effect_release(struct ResultOwner *owner);
void state_wait_menu_ready(struct ResultOwner *owner);
void state_countdown_then_clear(struct ResultOwner *owner);
void state_active_obj_release(struct ResultOwner *owner);
void state_obj_release_when_free(struct ResultOwner *owner);
void state_stop_menu_obj(struct ResultOwner *owner);
void state_free_saved_list(struct ResultOwner *owner);
void state_menu_open_active(struct ResultOwner *owner);
void state_show_figs(struct ResultOwner *owner);
void state_fig_active_call(struct ResultOwner *owner);
void state_call_active_callback(struct ResultOwner *owner);
void state_call_saved_if_flag(struct ResultOwner *owner);
void state_obj_wait_then_select(struct ResultOwner *owner);
void state_restore_saved_when_flag(struct ResultOwner *owner);
void state_place_sprite_at_obj(struct ResultOwner *owner);
void state_select_by_status(struct ResultOwner *owner);
void state_wait_result_then_close(struct ResultOwner *owner);
void state_cursor_anim_step(struct ResultOwner *owner);
void state_wait_free_then_2199(struct ResultOwner *owner);
void state_scroll_clamp_then_finish(struct ResultOwner *owner);
void state_wait_then_clear(struct ResultOwner *owner);

#endif /* GUARD_MENU_RESULT_SCREEN_H */
