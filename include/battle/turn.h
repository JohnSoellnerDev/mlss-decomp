#ifndef GUARD_BATTLE_TURN_H
#define GUARD_BATTLE_TURN_H

#include "global.h"

struct TaskNode;

void battle_begin_rounds(struct TaskNode *task);

void ko_pick_up_start(struct TaskNode *owner);

void turn_choose_target(struct TaskNode *owner);

void turn_run_action(struct TaskNode *owner);

#endif /* GUARD_BATTLE_TURN_H */
