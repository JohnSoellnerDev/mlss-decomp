#ifndef GUARD_HERO_OBJECT_STATES_H
#define GUARD_HERO_OBJECT_STATES_H

#include "global.h"

struct Actor;

/* The advanced form of Thunder Bros. (pair_tracked.c): Mario steps aside and bats the glowing Luigi at the
 * target with his hammer (A). When Luigi strikes it in time (B) it is blown off its place, else he slides
 * through under it and only tosses it up. */

void thunder_adv_start(struct Actor *self);
void thunder_adv_wait_mario(struct Actor *self);
void thunder_adv_swing(struct Actor *self);
void thunder_adv_weak_start(struct Actor *self);
void thunder_adv_weak_hit(struct Actor *self);
void thunder_adv_weak_wait(struct Actor *self);
void thunder_adv_weak_return(struct Actor *self);
void thunder_adv_bat(struct Actor *self);
void thunder_adv_bat_wait(struct Actor *self);
void thunder_adv_launch(struct Actor *self);
void thunder_adv_fly(struct Actor *self);
void thunder_adv_toss_rise(struct Actor *self);
void thunder_adv_toss_fly(struct Actor *self);
void thunder_adv_toss_return(struct Actor *self);
void thunder_adv_enemy_tossed(struct Actor *self);
void thunder_adv_blast(struct Actor *self);
void thunder_adv_blast_hop(struct Actor *self);
void thunder_adv_blast_land(struct Actor *self);
void thunder_adv_blast_return(struct Actor *self);
void thunder_adv_enemy_blasted(struct Actor *target);
void thunder_adv_blasted_land(struct Actor *self);
void thunder_adv_tossed_land(struct Actor *self);

#endif /* GUARD_HERO_OBJECT_STATES_H */
