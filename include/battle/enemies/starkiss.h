#ifndef GUARD_BATTLE_ENEMIES_STARKISS_H
#define GUARD_BATTLE_ENEMIES_STARKISS_H

#include "global.h"

struct Actor;

void starkiss_kiss_blow(struct Actor *obj);
void kiss_start(struct Actor *obj);
void kiss_fly(struct Actor *obj);
s32 kiss_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
s32 kiss_touch(struct Actor *obj, struct Actor *partner, s32 face);
void starkiss_kiss_end(struct Actor *obj);
u32 starkiss_kiss(struct Actor *obj);
void kiss_burst(struct Actor *obj);
void kiss_burst_on_hero(struct Actor *obj);
void starkiss_kiss_start(struct Actor *obj);
void starkiss_kiss_walk(struct Actor *obj);
void starkiss_kiss_show_hero(struct Actor *obj);
void starkiss_kiss_pucker(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_STARKISS_H */
