#ifndef GUARD_BATTLE_BATTLE_END_H
#define GUARD_BATTLE_BATTLE_END_H

#include "global.h"

struct TaskNode;

void battle_end_start(struct TaskNode *owner);
void battle_end_save_bros(struct TaskNode *owner);
void battle_end_count_rewards(struct TaskNode *owner);
void battle_fled_run(struct TaskNode *owner);
void result_screen_load(struct TaskNode *owner);

#endif /* GUARD_BATTLE_BATTLE_END_H */
