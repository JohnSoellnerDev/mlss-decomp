#ifndef GUARD_BATTLE_ENEMIES_ICE_SNIFIT_H
#define GUARD_BATTLE_ENEMIES_ICE_SNIFIT_H

#include "global.h"

struct Actor;

void ice_snifit_toss_throw(struct Actor *obj);
void ice_block_fly(struct Actor *obj);
void ice_snifit_shoot_approach(struct Actor *obj);
void ice_snifit_shoot_fire(struct Actor *obj);
void ice_snifit_shoot_next(struct Actor *obj);
s32 ice_shot_hit_by_jump(struct Actor *obj, struct Actor *partner, s32 face);
s32 ice_shot_touch(struct Actor *obj, struct Actor *partner, s32 face);
void ice_shot_fly(struct Actor *obj);
void ice_snifit_shoot_arrive(struct Actor *obj);

s32 ice_block_hit_by_hammer(struct Actor *obj, struct Actor *other, s32 face);
void ice_block_slide(struct Actor *obj);
void ice_snifit_toss_end(struct Actor *obj);

u32 ice_snifit_shoot(struct Actor *obj);
u32 ice_snifit_toss(struct Actor *obj);
void ice_shot_fall(struct Actor *obj);
void ice_shot_burst(struct Actor *obj);
void ice_snifit_shoot_charge(struct Actor *obj);
void ice_block_remove(struct Actor *obj);
void ice_snifit_toss_start(struct Actor *obj);
void ice_snifit_toss_raise(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_ICE_SNIFIT_H */
