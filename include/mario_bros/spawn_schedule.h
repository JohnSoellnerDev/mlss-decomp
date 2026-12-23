#ifndef GUARD_MARIO_BROS_SPAWN_SCHEDULE_H
#define GUARD_MARIO_BROS_SPAWN_SCHEDULE_H

#include "global.h"

struct MbSpawnList;

void mb_scene_buf_init(const struct MbSpawnList *spawns);
void mb_scene_set_intervals(void);
void mb_spawn_stage_bonus(void);
void mb_spawn_schedule_tick(void);
void mb_spawn_timers_tick(void);

#endif /* GUARD_MARIO_BROS_SPAWN_SCHEDULE_H */
