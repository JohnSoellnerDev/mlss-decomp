#ifndef GUARD_SCENE_WORLD_TASK_H
#define GUARD_SCENE_WORLD_TASK_H

#include "global.h"

struct BattleParams;
struct Task;
struct TaskNode;

/* World task: its start, init, per-frame ticks and frame hook, plus the owner's wait for its entry. */

struct Task *effect_start(struct Task *owner, u32 kind, const u8 *tag, struct BattleParams *params);
void owner_release(struct Task *owner, u32 mode);
void world_init(void);
void world_main_frame(void);
void world_tick(void);
void world_run_callback(struct Task *owner);
void owner_wait_entry(struct TaskNode *node);

#endif /* GUARD_SCENE_WORLD_TASK_H */
