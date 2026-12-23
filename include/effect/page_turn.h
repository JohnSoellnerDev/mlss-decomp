#ifndef GUARD_EFFECT_PAGE_TURN_H
#define GUARD_EFFECT_PAGE_TURN_H

#include "global.h"

struct TaskNode;

void page_turn_load_bg2(void);
struct TaskNode *page_turn_start(s32 n);
void page_turn_vblank(void);
void page_turn_end_vblank(void);
void page_turn_task(struct TaskNode *task);
struct TaskNode *page_turn_start_swapped(s32 dir);

#endif /* GUARD_EFFECT_PAGE_TURN_H */
