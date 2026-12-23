#ifndef GUARD_BATTLE_ENEMIES_KOOPALING_WAND_H
#define GUARD_BATTLE_ENEMIES_KOOPALING_WAND_H

#include "global.h"

struct Actor;

void koopaling_fireball_raise_wand(struct Actor *obj);
void koopaling_fireball_charge(struct Actor *obj);
void koopaling_fireball_charging(struct Actor *obj);
void koopaling_fireball_shoot(struct Actor *obj);
void wand_fireball_start(struct Actor *obj);
void wand_fireball_fly_back(struct Actor *obj);
void wand_fireball_wait(struct Actor *obj);
void wand_fireball_fly(struct Actor *obj);
s32 wand_fireball_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 kind);
s32 wand_fireball_touch(struct Actor *obj, struct Actor *partner, s32 kind);
void koopaling_fireball_end(struct Actor *obj);
s32 koopaling_fireball(struct Actor *obj);
void wand_fireball_turn_back(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_KOOPALING_WAND_H */
