#ifndef GUARD_BATTLE_ENEMIES_PIRANHA_PLANT_H
#define GUARD_BATTLE_ENEMIES_PIRANHA_PLANT_H

#include "global.h"

struct Actor;

s32 piranha_plant_spark_at_row(Actor *obj);
s32 piranha_plant_spark(Actor *obj);
s32 piranha_plant_clear_sprout(Actor *obj);
s32 piranha_plant_fire_at_row(Actor *obj);
s32 piranha_plant_sow(Actor *obj);
s32 piranha_plant_fire(Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_PIRANHA_PLANT_H */
