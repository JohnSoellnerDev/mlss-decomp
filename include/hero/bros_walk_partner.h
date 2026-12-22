#ifndef GUARD_HERO_BROS_WALK_PARTNER_H
#define GUARD_HERO_BROS_WALK_PARTNER_H

#include "global.h"

struct Actor;

/* Splash Bros., second part: both heroes drop on the target together, and the advanced form, in which Mario
 * bounces off Luigi a second time. The start of Swing Bros. (gMarioBrosAttacks[1]) follows; the rest of it is
 * in pair_regroup.c. */

void splash_bros_pair_rise(struct Actor *self);
void splash_bros_pair_dive_start(struct Actor *self);
void splash_bros_pair_dive(struct Actor *self);
void splash_bros_pair_return(struct Actor *self);
void splash_bros_luigi_leap(struct Actor *self);
void splash_bros_luigi_catch(struct Actor *self);
void splash_adv_turn_back(struct Actor *self);
void splash_adv_drop_start(struct Actor *self);
void splash_adv_land_on_luigi(struct Actor *self);
void splash_adv_low_hit(struct Actor *self);
void splash_adv_low_bounce(struct Actor *self);
void splash_adv_low_land(struct Actor *self);
void splash_adv_low_return(struct Actor *self);
void splash_adv_launch(struct Actor *self);
void splash_adv_rise(struct Actor *self);
void splash_adv_dive_start(struct Actor *self);
void splash_adv_dive(struct Actor *self);
void splash_adv_bounce_off(struct Actor *self);
void splash_adv_tumble(struct Actor *self);
void splash_adv_return(struct Actor *self);
void splash_bros_pair_hang(struct Actor *self);
void splash_bros_luigi_join(struct Actor *self);
void splash_bros_luigi_stop(struct Actor *self);
void splash_bros_mario_arrive(struct Actor *self);
void splash_bros_luigi_wind_up(struct Actor *self);
void splash_bros_idle(struct Actor *self);
u32 swing_bros_start(struct Actor *self);
void swing_bros_line_up(struct Actor *self);

#endif /* GUARD_HERO_BROS_WALK_PARTNER_H */
