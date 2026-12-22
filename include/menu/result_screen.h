#ifndef GUARD_MENU_RESULT_SCREEN_H
#define GUARD_MENU_RESULT_SCREEN_H

#include "global.h"
#include "struct/stack_arg.h"

struct PartTemplate;
struct TaskNode;
struct TaskNode;

/* The first half of a ResultCount: the number that is added */
struct ResultGain
{
    u8 filler0[4];
    u32 gainBcd;
    u32 total; /* without the gain */
    u32 totalBcd;
    s16 until; /* ResultCount.until for this number */
    s16 start; /* of the count, by the owner's timer */
    s16 frames;
    s16 gain;
    s16 y;
    u16 x : 12;
    u16 restX : 4;
};

/* A number of the result screen that counts up by a gain (create_display_entry), a task of
 * World.drawTasks. */
struct ResultCount
{
    struct ResultCount *next;
    void (*fn)(struct ResultCount *);
    struct TaskNode *owner; /* its timer is the clock */

    union
    {
        struct ResultGain *gain; /* a node of the sprite nodes' pool */
        s32 total; /* with the gain, once it has been added */
    } u;

    s16 until; /* bits 0-11: it is drawn in palette 12 until then; bit 12: x is its left edge */
    s16 x;
    s16 y;
    s16 arrowX;
    s16 limit; /* -1: 999999, -2: 9999, else the number itself */
    u8 filler1A[2];
};

/* Battle result screen: EXP and coin tally, level-up stat screen and the hero entry panel. */

void state_heroes_walk_to_end(struct TaskNode *owner);
void state_draw_rows(struct TaskNode *owner);
struct ResultCount *create_display_entry(struct TaskNode *owner, u32 gain, u32 total, u32 limit,
                                         HalfArg gainUntil, HalfArg totalUntil, HalfArg start, HalfArg frames,
                                         u32 gainX, u32 gainY, u32 totalX, u32 totalY, s32 arrowX);
void state_display_entry_draw(struct ResultCount *count);
void state_create_display_entries(struct TaskNode *owner);
void obj_apply_world_mode(struct ActorPart *fig);
void state_result_wait_confirm(struct TaskNode *owner);
void state_assign_figure(struct TaskNode *owner);
void state_show_hero_label(struct TaskNode *owner);
void state_figure_jump_start(struct TaskNode *owner);
void task_countdown_digits(struct TaskNode *obj);
void state_digits_slide(struct TaskNode *obj);
void state_figure_land(struct TaskNode *owner);
void state_tally_hero_stats(struct TaskNode *owner);
void state_slide_back(struct TaskNode *owner);
void state_create_result_entries(struct TaskNode *owner);
void task_draw_sprite_row(struct TaskNode *owner);
void state_hero_entry_timeline(struct TaskNode *owner);
void state_scroll_entry_to_focus(struct TaskNode *owner);
void state_select_pose(struct TaskNode *owner);
void hero_panel_digits(u8 *digits, u32 level, u16 *statList, u16 *gains, u32 stat, s32 hero);
void state_show_hero_panel(struct TaskNode *owner);
u32 draw_digit_cycle(struct TaskNode *owner, s32 framesPerDigit);
void state_digit_input_wait(struct TaskNode *owner);
void state_draw_value_step(struct TaskNode *owner);
void state_add_points_to_hero(struct TaskNode *owner);
void state_entry_countdown(struct TaskNode *owner);
void state_hero_select_confirm(struct TaskNode *owner);
void state_init_map_tiles(struct TaskNode *owner);
void state_toggle_map_tiles(struct TaskNode *owner);
void state_move_to_target(struct TaskNode *owner);
void state_draw_pose_digits(struct TaskNode *owner);
void state_build_hero_sprites(struct TaskNode *owner);
void state_orbit_sprites(struct TaskNode *owner);
void state_apply_hero_stats(struct TaskNode *owner);
void state_menu_open_wait(struct TaskNode *owner);
void set_text_ptrs(u32 entry);
u8 *next_text_id(void);
u8 world_list_idle(void);
void symbol_add(s32 icon, s32 amount);
void oam_add_status_icons(void);
void state_marker_show(struct TaskNode *owner);
void state_marker_reset(struct TaskNode *owner);
void state_marker_place_hero(struct TaskNode *owner);
void state_marker_text_place(struct TaskNode *owner);
void state_marker_gfx_place(struct TaskNode *owner);
void state_hero_anim_notify(struct TaskNode *owner);
void state_hero_anim_when_active(struct TaskNode *owner);
void state_heroes_anim_stop(struct TaskNode *owner);
void state_menu_build(struct TaskNode *owner);
void state_menu_slide_in(struct TaskNode *owner);
void state_menu_alloc_scene(struct TaskNode *owner);
void state_menu_scroll_wait(struct TaskNode *owner);
void menu_init_clear(void *shape);
void state_clear_menu_flag_and_end(struct TaskNode *owner);
void state_menu_scroll_stop(struct TaskNode *owner);
void state_menu_scroll_begin(struct TaskNode *owner);
void state_menu_clear_vram(struct TaskNode *owner);
void state_wait_menu_clear(struct TaskNode *owner);
void menu_open_setup(void);
void state_hero_sprite_check(struct TaskNode *owner);
void state_hero_anim_then_notify(struct TaskNode *owner);
void state_marker_reset_then_anim(struct TaskNode *owner);
void state_marker_reset_then_text(struct TaskNode *owner);
void state_queue_texts(struct TaskNode *owner);
void add_random_symbol_200(void);
void chance_add_symbol(const struct PartTemplate *template, s32 bonus, s32 sure);
void copy_obj_mode_to_world(struct Actor *obj);
void set_world_mode_byte(u8 mode);
void state_sprite_park(struct TaskNode *owner);
void state_wait_obj_active(struct TaskNode *owner);
void state_pose_draw_free(struct TaskNode *owner);
void state_fx_step_counter(struct TaskNode *owner);
void state_obj_anim_5_when_active(struct TaskNode *owner);
void state_map_copy_and_list(struct TaskNode *owner);
void draw_obj_at_xy(struct TaskNode *owner);
void state_spawn_list_entry(struct TaskNode *owner);
void draw_entry_flags(struct ResultCount *count);
void state_load_record_when_free(struct TaskNode *owner);
void state_clear_hero_flags(struct TaskNode *owner);
void state_effect_mode_2(struct TaskNode *owner);
void state_effect_release(struct TaskNode *owner);
void state_wait_menu_ready(struct TaskNode *owner);
void state_countdown_then_clear(struct TaskNode *owner);
void state_active_obj_release(struct TaskNode *owner);
void state_obj_release_when_free(struct TaskNode *owner);
void state_stop_menu_obj(struct TaskNode *owner);
void state_free_saved_list(struct TaskNode *owner);
void state_menu_open_active(struct TaskNode *owner);
void state_show_figs(struct TaskNode *owner);
void state_fig_active_call(struct TaskNode *owner);
void state_call_active_callback(struct TaskNode *owner);
void state_call_saved_if_flag(struct TaskNode *owner);
void state_obj_wait_then_select(struct TaskNode *owner);
void state_restore_saved_when_flag(struct TaskNode *owner);
void state_place_sprite_at_obj(struct TaskNode *owner);
void state_select_by_status(struct TaskNode *owner);
void state_wait_result_then_close(struct TaskNode *owner);
void state_cursor_anim_step(struct TaskNode *owner);
void state_wait_free_then_2199(struct TaskNode *owner);
void state_scroll_clamp_then_finish(struct TaskNode *owner);
void state_wait_then_clear(struct TaskNode *owner);

#endif /* GUARD_MENU_RESULT_SCREEN_H */
