#ifndef GUARD_BATTLE_ENEMIES_EEKER_H
#define GUARD_BATTLE_ENEMIES_EEKER_H

#include "global.h"

struct Actor;

void eeker_lob_approach(struct Actor *obj);
void eeker_lob_charge(struct Actor *obj);
void eeker_lob_charge_on(struct Actor *obj);
void eeker_lob_step_back(struct Actor *obj);
void eeker_spawn_drop(struct Actor *obj);
void eeker_hit_wait(struct Actor *obj);
void eeker_drop_fly(struct Actor *obj);
void eeker_lunge_approach(struct Actor *obj);
void eeker_lunge_arrive(struct Actor *obj);

s32 eeker_drop_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
s32 eeker_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 face);
void eeker_lob_ready(struct Actor *obj);
void eeker_lob_arrive(struct Actor *obj);

s32 eeker_lunge(struct Actor *obj);
s32 eeker_lob(struct Actor *obj);
void eeker_lunge_threaten(struct Actor *obj);
void eeker_lunge_start(struct Actor *obj);
void eeker_lob_aim(struct Actor *obj);
void eeker_lob_start(struct Actor *obj);

void eeker_lunge_threaten_on(struct Actor *obj);
void eeker_lob_throw(struct Actor *obj);
void eeker_lunge_strike(struct Actor *obj);
void eeker_lob_next(struct Actor *obj);
void eeker_lunge_hit(struct Actor *obj);
void eeker_lob_done(struct Actor *obj);
void eeker_lob_wait_next(struct Actor *obj);
void eeker_lunge_end(struct Actor *obj);
void eeker_lob_wait_drops(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_EEKER_H */
