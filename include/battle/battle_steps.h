#ifndef GUARD_BATTLE_BATTLE_STEPS_H
#define GUARD_BATTLE_BATTLE_STEPS_H

#include "global.h"

struct Actor;
struct PartTemplate;
struct ResultCount;
struct TaskNode;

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

#endif /* GUARD_BATTLE_BATTLE_STEPS_H */
