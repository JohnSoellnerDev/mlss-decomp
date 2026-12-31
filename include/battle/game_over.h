#ifndef GUARD_BATTLE_GAME_OVER_H
#define GUARD_BATTLE_GAME_OVER_H

#include "global.h"

struct TaskNode;

void game_over_wipe_finish(struct TaskNode *owner);
void game_over_start(void);

#endif /* GUARD_BATTLE_GAME_OVER_H */
