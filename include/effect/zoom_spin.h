#ifndef GUARD_EFFECT_ZOOM_SPIN_H
#define GUARD_EFFECT_ZOOM_SPIN_H

#include "global.h"

struct TaskNode;

void zoom_spin_load_bg2(s32 n);
struct TaskNode *zoom_spin_start(s32 n);
void zoom_spin_vblank(void);
void zoom_spin_end_vblank(void);
void zoom_spin_task(struct TaskNode *task);
struct TaskNode *zoom_spin_start_swapped(s32 dir);

#endif /* GUARD_EFFECT_ZOOM_SPIN_H */
