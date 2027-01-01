#ifndef GUARD_BATTLE_TURN_H
#define GUARD_BATTLE_TURN_H

#include "global.h"

struct TaskNode;

void battle_begin_rounds(TaskNode *task);

void ko_pick_up_start(TaskNode *owner);

void turn_choose_target(TaskNode *owner);

void turn_run_action(TaskNode *owner);

#endif /* GUARD_BATTLE_TURN_H */
