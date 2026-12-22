#ifndef GUARD_ACTOR_COMPANION_HOP_H
#define GUARD_ACTOR_COMPANION_HOP_H

#include "global.h"

struct Actor;
struct Actor;

/* The attacks of the Spiky Snifit: it throws a spiked ball or an item, which hops on its way when it is not
 * aimed at the hero directly. */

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

#endif /* GUARD_ACTOR_COMPANION_HOP_H */
