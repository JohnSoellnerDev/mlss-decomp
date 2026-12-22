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
void battle_end_load_bros(struct TaskNode *owner);
void battle_end_finish(struct TaskNode *owner);
void set_text_ptrs(u32 entry);
u8 *next_text_id(void);
u8 world_list_idle(void);
void reward_add(s32 icon, s32 amount);
void oam_add_status_icons(void);
void hint_scene_notice(struct TaskNode *owner);
void hint_scene_other_turns(struct TaskNode *owner);
void hint_scene_other_asks(struct TaskNode *owner);
void hint_scene_tell(struct TaskNode *owner);
void hint_scene_other_wonders(struct TaskNode *owner);
void hint_scene_other_gets_it(struct TaskNode *owner);
void hint_scene_cheer(struct TaskNode *owner);
void hint_scene_end(struct TaskNode *owner);
void game_over_show_text(struct TaskNode *owner);
void game_over_text_falls(struct TaskNode *owner);
void game_over_wipe_start(struct TaskNode *owner);
void game_over_wipe_close(struct TaskNode *owner);
void game_over_wipe_done(void *shape);
void game_over_end(struct TaskNode *owner);
void game_over_wipe_finish(struct TaskNode *owner);
void game_over_wipe_pause(struct TaskNode *owner);
void game_over_prepare_bg(struct TaskNode *owner);
void game_over_wait_panels(struct TaskNode *owner);
void game_over_start(void);
void hint_scene_cheer_end(struct TaskNode *owner);
void hint_scene_gesture(struct TaskNode *owner);
void hint_scene_told(struct TaskNode *owner);
void hint_scene_asked(struct TaskNode *owner);
void hint_scene_start(struct TaskNode *owner);
void reward_add_mushrooms(void);
void reward_add_drop(const struct PartTemplate *template, s32 bonus, s32 sure);
void dodge_signs_show_attack(struct Actor *obj);
void hint_window_set_mode(u8 mode);
void state_sprite_park(struct TaskNode *owner);
void state_wait_obj_active(struct TaskNode *owner);
void state_pose_draw_free(struct TaskNode *owner);
void state_fx_step_counter(struct TaskNode *owner);
void state_obj_anim_5_when_active(struct TaskNode *owner);
void state_map_copy_and_list(struct TaskNode *owner);
void draw_obj_at_xy(struct TaskNode *owner);
void state_spawn_list_entry(struct TaskNode *owner);
void draw_entry_flags(struct ResultCount *count);
void result_screen_wait_load(struct TaskNode *owner);
void battle_end_fled(struct TaskNode *owner);
void battle_end_lost(struct TaskNode *owner);
void battle_end_won(struct TaskNode *owner);
void turn_wait_enemy_script(struct TaskNode *owner);
void turn_resume_action(struct TaskNode *owner);
void turn_load_attack(struct TaskNode *owner);
void turn_start_item(struct TaskNode *owner);
void turn_load_item(struct TaskNode *owner);
void target_marks_hide(struct TaskNode *owner);
void turn_start_enemy_script(struct TaskNode *owner);
void ko_pick_up_land(struct TaskNode *owner);
void ko_react_wait(struct TaskNode *owner);
void turn_wait_got_up(struct TaskNode *owner);
void turn_wait_status_end(struct TaskNode *owner);
void turn_poison_wait(struct TaskNode *owner);
void turn_regen_wait(struct TaskNode *owner);
void turn_regen_effect(struct TaskNode *owner);
void turn_regen_load(struct TaskNode *owner);
void state_wait_result_then_close(struct TaskNode *owner);
void state_cursor_anim_step(struct TaskNode *owner);
void battle_fled_start(struct TaskNode *owner);
void state_scroll_clamp_then_finish(struct TaskNode *owner);
void state_wait_then_clear(struct TaskNode *owner);

#endif /* GUARD_MENU_RESULT_SCREEN_H */
