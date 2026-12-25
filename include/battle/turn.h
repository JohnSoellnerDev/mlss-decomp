#ifndef GUARD_BATTLE_TURN_H
#define GUARD_BATTLE_TURN_H

#include "global.h"

struct TaskNode;

/* The bit of a side in the masks of busy sides */
#define SIDE_BIT(side) (1 << (side))

void battle_begin_rounds(struct TaskNode *task);
void battle_begin_wait(struct TaskNode *task);
void turn_end(struct TaskNode *owner);
void turn_next_battler(struct TaskNode *task);
void turn_start(struct TaskNode *owner);
void turn_regen_start(struct TaskNode *owner);
void turn_regen_apply(struct TaskNode *owner);
void turn_poison_check(struct TaskNode *owner);
void turn_count_statuses(struct TaskNode *owner);
void turn_act(struct TaskNode *owner);

void ko_react_start(struct TaskNode *owner);
void ko_pick_up_start(struct TaskNode *owner);
void ko_pick_up_end(struct TaskNode *obj);
void ko_put_down_start(struct TaskNode *owner);
void ko_put_down_jump(struct TaskNode *owner);
void ko_put_down_land(struct TaskNode *obj);

void turn_build_commands(struct TaskNode *obj);
void turn_bros_step_forward(struct TaskNode *owner);
void turn_bros_stand(struct TaskNode *owner);
void turn_show_commands(struct TaskNode *owner);
void turn_choose_command(struct TaskNode *owner);

void turn_aim_solo_attack(void);
void turn_choose_solo_attack(struct TaskNode *owner);
void turn_choose_bros_attack(struct TaskNode *owner);
void turn_choose_item(struct TaskNode *owner);
void target_marks_place(void);
void target_marks_show(struct TaskNode *owner);
void turn_choose_target(struct TaskNode *owner);
void turn_choose_both_bros(struct TaskNode *owner);

u32 battle_actors_step(void);
void turn_start_attack(struct TaskNode *owner);
void turn_run_action(struct TaskNode *owner);
void turn_drain_start(struct TaskNode *owner);
void turn_finish_action(struct TaskNode *owner);
void turn_check_sides(struct TaskNode *owner);

#endif /* GUARD_BATTLE_TURN_H */
