#ifndef GUARD_BATTLE_ENEMIES_SPIKY_SNIFIT_H
#define GUARD_BATTLE_ENEMIES_SPIKY_SNIFIT_H

#include "global.h"

struct Actor;

void spiky_snifit_throw_release(struct Actor *obj);
void snifit_throw_start_hop(struct Actor *obj);
void snifit_throw_fly(struct Actor *obj);
s32 snifit_throw_hit_by_hammer(struct Actor *obj, struct Actor *partner, s32 kind);
s32 snifit_throw_touch_item(struct Actor *obj, struct Actor *partner, s32 kind);
void spiky_snifit_throw_end(struct Actor *obj);
u32 spiky_snifit_throw_straight(struct Actor *obj);
u32 spiky_snifit_throw_hop(struct Actor *obj);
void snifit_throw_knocked_down(struct Actor *obj);
void spiky_snifit_throw_start(struct Actor *obj);
void spiky_snifit_throw_reach_back(struct Actor *obj);
void spiky_snifit_throw_swing(struct Actor *obj);

#endif /* GUARD_BATTLE_ENEMIES_SPIKY_SNIFIT_H */
