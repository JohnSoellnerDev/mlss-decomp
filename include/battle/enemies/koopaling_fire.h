#ifndef GUARD_BATTLE_ENEMIES_KOOPALING_FIRE_H
#define GUARD_BATTLE_ENEMIES_KOOPALING_FIRE_H

#include "global.h"

struct Actor;

void koopaling_fireball_get_ready(struct Actor *obj);
void koopaling_fireball_charge(struct Actor *obj);
void koopaling_fireball_charging(struct Actor *obj);
void koopaling_fireball_shoot(struct Actor *obj);
void koopaling_fire_start(struct Actor *obj);
void koopaling_fire_fly_back(struct Actor *obj);
void koopaling_fire_wait(struct Actor *obj);
void koopaling_fire_fly(struct Actor *obj);
s32 koopaling_fire_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face);
s32 koopaling_fire_touch(struct Actor *obj, struct Actor *partner, s32 face);
void koopaling_fireball_end(struct Actor *obj);
s32 koopaling_fireball(struct Actor *obj);
void koopaling_fire_turn_back(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_KOOPALING_FIRE_H */
