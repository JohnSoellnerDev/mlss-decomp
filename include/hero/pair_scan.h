#ifndef GUARD_HERO_PAIR_SCAN_H
#define GUARD_HERO_PAIR_SCAN_H

#include "global.h"

struct Actor;

/* Cyclone Bros. (gLuigiBrosAttacks[4]): Luigi hammers Mario flat (B) and jumps on him; mashing A during the
 * jump winds Mario up. Then the two spin from enemy to enemy, each hit costing one turn of the winding, and the
 * D-pad picks the next enemy. The advanced form ends with a last blow (B, then A). The attack starts in
 * jitter_place.c; the start of Fire Bros. (pair_child.c) follows. */

void cyclone_bros_wait_mario(struct Actor *self);
void cyclone_bros_get_ready(struct Actor *self);
void cyclone_bros_raise_hammer(struct Actor *self);
void cyclone_bros_hammer_mario(struct Actor *self);
void cyclone_bros_missed_start(struct Actor *self);
void cyclone_bros_missed_swing(struct Actor *self);
void cyclone_bros_missed_push(struct Actor *self);
void cyclone_bros_missed_hit(struct Actor *self);
void cyclone_bros_missed_recoil(struct Actor *self);
void cyclone_bros_missed_fall(struct Actor *self);
void cyclone_bros_missed_return(struct Actor *self);
void cyclone_bros_strike(struct Actor *self);
void cyclone_bros_strike_wait(struct Actor *self);
void cyclone_bros_flatten(struct Actor *self);
void cyclone_bros_wind_up(struct Actor *self);
void cyclone_bros_unroll(struct Actor *self);
void cyclone_bros_spin(struct Actor *self);
void cyclone_bros_pick_next(struct Actor *self);
void cyclone_bros_slow_down(struct Actor *self);
void cyclone_bros_dizzy(struct Actor *self);
void cyclone_bros_luigi_fall(struct Actor *self);
void cyclone_bros_luigi_return(struct Actor *self);
void cyclone_bros_mario_drop(struct Actor *self);
void cyclone_bros_mario_return(struct Actor *self);
void cyclone_bros_pick_target(struct Actor *self);
u32 cyclone_bros_target_keys(struct Actor *self);
void cyclone_adv_start(struct Actor *self);
void cyclone_adv_get_ready(struct Actor *self);
void cyclone_adv_swing(struct Actor *self);
void cyclone_adv_weak_hit(struct Actor *self);
void cyclone_adv_weak_return(struct Actor *self);
void cyclone_adv_good_swing(struct Actor *self);
void cyclone_adv_good_hit(struct Actor *self);
void cyclone_adv_good_return(struct Actor *self);
void cyclone_bros_mario_land(struct Actor *self);
void cyclone_bros_missed_land(struct Actor *self);
void cyclone_bros_luigi_arrive(struct Actor *self);
u32 fire_bros_start(struct Actor *self);
void fire_bros_line_up(struct Actor *self);

#endif /* GUARD_HERO_PAIR_SCAN_H */
