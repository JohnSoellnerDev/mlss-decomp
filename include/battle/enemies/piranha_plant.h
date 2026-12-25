#ifndef GUARD_BATTLE_ENEMIES_PIRANHA_PLANT_H
#define GUARD_BATTLE_ENEMIES_PIRANHA_PLANT_H

#include "global.h"

struct Actor;

void piranha_plant_spit_inhale(struct Actor *obj);
void piranha_plant_spit_shoot(struct Actor *obj);
void piranha_plant_sow_spit(struct Actor *obj);
void piranha_plant_sow_grow(struct Actor *obj);
void piranha_seed_fly(struct Actor *obj);
void piranha_plant_sow_wait(struct Actor *obj);
void piranha_ball_fly(struct Actor *obj);
void piranha_plant_spit_end(struct Actor *obj);
void piranha_plant_spit_aim(struct Actor *obj);

s32 piranha_plant_spark_at_row(struct Actor *obj);
s32 piranha_plant_spark(struct Actor *obj);
s32 piranha_plant_clear_sprout(struct Actor *obj);
s32 piranha_plant_fire_at_row(struct Actor *obj);
s32 piranha_plant_sow(struct Actor *obj);
s32 piranha_plant_fire(struct Actor *obj);

void piranha_plant_clear_sprout_now(struct Actor *obj);
void piranha_plant_sow_start(struct Actor *obj);
void piranha_plant_spit_start(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_PIRANHA_PLANT_H */
