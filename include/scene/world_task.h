#ifndef GUARD_SCENE_WORLD_TASK_H
#define GUARD_SCENE_WORLD_TASK_H

#include "global.h"

struct BattleParams;
struct Task;
struct TaskNode;

/* The task of a battle: its start and end, and one frame of it. */

struct Task *battle_task_init(struct Task *task, u32 kind, const u8 *tag, struct BattleParams *params);
void battle_task_destroy(struct Task *task, u32 flags);
void battle_init(void);
void battle_frame(void);
void battle_setup_frame(void);
void battle_task_update(struct Task *task);
void battle_start_music(struct TaskNode *node);

#endif /* GUARD_SCENE_WORLD_TASK_H */
