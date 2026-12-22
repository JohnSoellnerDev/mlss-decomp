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

/* A number of the result screen that counts up by a gain (result_count_add), a task of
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

void result_bros_walk_up(struct TaskNode *owner);
void result_draw_rewards(struct TaskNode *owner);
struct ResultCount *result_count_add(struct TaskNode *owner, u32 gain, u32 total, u32 limit,
                                     HalfArg gainUntil, HalfArg totalUntil, HalfArg start, HalfArg frames,
                                     u32 gainX, u32 gainY, u32 totalX, u32 totalY, s32 arrowX);
void result_count_draw(struct ResultCount *count);
void result_counts_start(struct TaskNode *owner);
void result_bro_pose(struct ActorPart *fig);
void result_count_up(struct TaskNode *owner);
void level_up_find_bro(struct TaskNode *owner);
void level_up_load_gfx(struct TaskNode *owner);
void level_up_bro_jumps(struct TaskNode *owner);
void level_number_draw_big(struct TaskNode *obj);
void level_number_shrink(struct TaskNode *obj);
void level_up_bro_lands(struct TaskNode *owner);
void level_up_raise_level(struct TaskNode *owner);
void level_up_slide_start(struct TaskNode *owner);
void level_up_slide_left(struct TaskNode *owner);
void bonus_cursor_draw_rope(struct TaskNode *owner);
void level_up_count_stats(struct TaskNode *owner);
void bonus_cursor_slide_in(struct TaskNode *owner);
void bonus_choose_stat(struct TaskNode *owner);
void bonus_digits_roll(u8 *digits, u32 level, u16 *statList, u16 *gains, u32 stat, s32 hero);
void bonus_roulette_start(struct TaskNode *owner);
u32 bonus_roulette_draw(struct TaskNode *owner, s32 framesPerDigit);
void bonus_roulette_run(struct TaskNode *owner);
void bonus_roulette_stop(struct TaskNode *owner);
void bonus_add_points(struct TaskNode *owner);
void bonus_count_up(struct TaskNode *owner);
void level_up_wait_key(struct TaskNode *owner);
void level_up_border_start(struct TaskNode *owner);
void level_up_border_anim(struct TaskNode *owner);
void level_up_bro_returns(struct TaskNode *owner);
void level_up_new_number(struct TaskNode *owner);
void level_up_ring_start(struct TaskNode *owner);
void level_up_ring_grow(struct TaskNode *owner);
void battle_end_load_bros(struct TaskNode *owner);
void battle_end_finish(struct TaskNode *owner);
void hint_texts_set(u32 entry);
u8 *hint_text_next(void);
u8 battle_is_idle(void);
void reward_add(s32 icon, s32 amount);
void reward_icons_draw(void);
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
void level_up_banner_anim(struct TaskNode *owner);
void level_up_wait_pose(struct TaskNode *owner);
void bonus_burst_wait(struct TaskNode *owner);
void bonus_roulette_slow_down(struct TaskNode *owner);
void bonus_cursor_ready(struct TaskNode *owner);
void level_up_show_stats(struct TaskNode *owner);
void level_number_draw(struct TaskNode *owner);
void level_up_wait_load(struct TaskNode *owner);
void result_count_draw_total(struct ResultCount *count);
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
void level_up_darken(struct TaskNode *owner);
void bonus_show_points(struct TaskNode *owner);
void battle_fled_start(struct TaskNode *owner);
void bonus_cursor_slide_out(struct TaskNode *owner);
void level_up_hold_dark(struct TaskNode *owner);

#endif /* GUARD_MENU_RESULT_SCREEN_H */
