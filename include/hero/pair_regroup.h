#ifndef GUARD_HERO_PAIR_REGROUP_H
#define GUARD_HERO_PAIR_REGROUP_H

#include "global.h"

struct Actor;

/* Swing Bros. (gMarioBrosAttacks[1]): Luigi runs to Mario, who grabs him (A) and swings him round while A is
 * held; letting go throws him at the marked enemy, and B on arrival makes it a good hit. Starts in
 * bros_walk_partner.c, ends in pair_to_partner.c. */

void swing_bros_wait_luigi(struct Actor *self);
void swing_bros_get_ready(struct Actor *self);
void swing_bros_luigi_run(struct Actor *self);
void swing_bros_grab(struct Actor *self);
void swing_bros_missed_fall(struct Actor *self);
void swing_bros_missed_aim(struct Actor *self);
void swing_bros_missed_hop(struct Actor *self);
void swing_bros_missed_recoil(struct Actor *self);
void swing_bros_missed_return(struct Actor *self);
void swing_bros_spin_start(struct Actor *self);
void swing_bros_spin_slow(struct Actor *self);
void swing_bros_spin_medium(struct Actor *self);
void swing_bros_spin_fast(struct Actor *self);
void swing_bros_slip_throw(struct Actor *self);
void swing_bros_slip_aim(struct Actor *self);
void swing_bros_slip_hop(struct Actor *self);
void swing_bros_slip_hit(struct Actor *self);
void swing_bros_throw_slow(struct Actor *self);
void swing_bros_fly_slow(struct Actor *self);
void swing_bros_throw_medium(struct Actor *self);
void swing_bros_fly_medium(struct Actor *self);
void swing_bros_throw_fast(struct Actor *self);
void swing_bros_fly_fast(struct Actor *self);

#endif /* GUARD_HERO_PAIR_REGROUP_H */
