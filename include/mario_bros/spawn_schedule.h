#ifndef GUARD_MARIO_BROS_SPAWN_SCHEDULE_H
#define GUARD_MARIO_BROS_SPAWN_SCHEDULE_H

#include "global.h"

struct MbSpawnList;

/* For every stage (MbGame.sceneNumber) */
extern const u8 gSceneNoFreezie[24];
extern const u8 gSceneFrozenFloors[24];
extern const u32
    gUnusedEnemyKinds[4]; /* a Spiny, a Sidestepper, a Fighter Fly and a Freezie; nobody reads it */
extern const u8 gSceneRedFireballs[24]; /* indices into gRedFireballTimes and gGreenFireballTimes */
extern const u8 gSceneGreenFireballs[24];
extern const u8 gBattleSceneFireballs[12]; /* both */

/* Frames until the first fireball; 0: none */
extern const u16 gRedFireballTimes[5];
extern const u16 gGreenFireballTimes[5];

void mb_spawn_init(const struct MbSpawnList *spawns);
void mb_spawn_enemies(void);
void mb_spawn_set_fireball_timers(void);
void mb_spawn_fireballs(void);
void mb_spawn_icicles(void);
void mb_spawn_freezie(void);

#endif /* GUARD_MARIO_BROS_SPAWN_SCHEDULE_H */
