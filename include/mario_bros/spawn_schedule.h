#ifndef GUARD_MARIO_BROS_SPAWN_SCHEDULE_H
#define GUARD_MARIO_BROS_SPAWN_SCHEDULE_H

#include "global.h"

struct MbSpawnList;

void mb_spawn_init(const struct MbSpawnList *spawns);
void mb_spawn_enemies(void);
void mb_spawn_set_fireball_timers(void);
void mb_spawn_fireballs(void);
void mb_spawn_icicles(void);
void mb_spawn_freezie(void);

#endif /* GUARD_MARIO_BROS_SPAWN_SCHEDULE_H */
