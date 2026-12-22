#ifndef GUARD_HERO_BROS_WALK_PARTNER_H
#define GUARD_HERO_BROS_WALK_PARTNER_H

#include "global.h"

struct Actor;

/* Splash Bros., second part: both heroes drop on the target together, and the advanced form, in which Mario
 * bounces off Luigi a second time. The start of Swing Bros. (gMarioBrosAttacks[1]) follows; the rest of it is
 * in pair_regroup.c. */

void splash_bros_pair_rise(struct Actor *body);
void splash_bros_pair_dive_start(struct Actor *body);
void splash_bros_pair_dive(struct Actor *body);
void splash_bros_pair_return(struct Actor *obj);
void splash_bros_luigi_leap(struct Actor *body);
void splash_bros_luigi_catch(struct Actor *body);
void splash_adv_turn_back(struct Actor *body);
void splash_adv_drop_start(struct Actor *body);
void splash_adv_land_on_luigi(struct Actor *body);
void splash_adv_low_hit(struct Actor *body);
void splash_adv_low_bounce(struct Actor *body);
void splash_adv_low_land(struct Actor *body);
void splash_adv_low_return(struct Actor *body);
void splash_adv_launch(struct Actor *body);
void splash_adv_rise(struct Actor *body);
void splash_adv_dive_start(struct Actor *body);
void splash_adv_dive(struct Actor *body);
void splash_adv_bounce_off(struct Actor *body);
void splash_adv_tumble(struct Actor *body);
void splash_adv_return(struct Actor *body);
void splash_bros_pair_hang(struct Actor *obj);
void splash_bros_luigi_join(struct Actor *body);
void splash_bros_luigi_stop(struct Actor *obj);
void splash_bros_mario_arrive(struct Actor *body);
void splash_bros_luigi_wind_up(struct Actor *body);
void splash_bros_idle(struct Actor *body);
u32 swing_bros_start(struct Actor *body);
void swing_bros_line_up(struct Actor *body);

#endif /* GUARD_HERO_BROS_WALK_PARTNER_H */
