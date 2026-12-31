#ifndef GUARD_BATTLE_BATTLE_REWARDS_H
#define GUARD_BATTLE_BATTLE_REWARDS_H

#include "global.h"

struct TaskNode;

void battle_end_load_bros(struct TaskNode *owner);
void hint_texts_set(u32 entry);
u8 *hint_text_next(void);

#endif /* GUARD_BATTLE_BATTLE_REWARDS_H */
