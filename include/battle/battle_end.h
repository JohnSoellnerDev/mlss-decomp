#ifndef GUARD_BATTLE_BATTLE_END_H
#define GUARD_BATTLE_BATTLE_END_H

#include "global.h"

struct TaskNode;

/* The part of a turn in which somebody acts, what follows from it, and the end of a battle: saving the bros' HP
 * and counting the rewards. */

u32 battle_actors_step(void);
void turn_start_attack(struct TaskNode *owner);
void turn_run_action(struct TaskNode *owner);
void turn_drain_start(struct TaskNode *owner);
void turn_finish_action(struct TaskNode *owner);
void turn_check_sides(struct TaskNode *owner);
void battle_end_start(struct TaskNode *owner);
void battle_end_save_bros(struct TaskNode *owner);
void battle_end_count_rewards(struct TaskNode *owner);
void battle_fled_run(struct TaskNode *owner);
void result_screen_load(struct TaskNode *owner);

#endif /* GUARD_BATTLE_BATTLE_END_H */
