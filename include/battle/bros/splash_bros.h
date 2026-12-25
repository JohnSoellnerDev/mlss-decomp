#ifndef GUARD_BATTLE_BROS_SPLASH_BROS_H
#define GUARD_BATTLE_BROS_SPLASH_BROS_H

#include "global.h"

struct Actor;

s32 splash_bros_start(struct Actor *self);
void splash_bros_line_up(struct Actor *self);
void splash_bros_wait_luigi(struct Actor *self);
void splash_bros_wind_up(struct Actor *self);

void splash_bros_leap(struct Actor *self);
void splash_bros_land_on_luigi(struct Actor *self);
void splash_bros_spring(struct Actor *self);
void splash_bros_low_drop(struct Actor *self);
void splash_bros_low_return(struct Actor *self);

void splash_bros_soar(struct Actor *self);
void splash_bros_reach_top(struct Actor *self);
void splash_bros_glide(struct Actor *self);
void splash_bros_over_target(struct Actor *self);

void splash_bros_solo_dive_start(struct Actor *self);
void splash_bros_solo_dive(struct Actor *self);
void splash_bros_solo_return(struct Actor *self);
void splash_bros_luigi_walk(struct Actor *self);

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

#endif /* GUARD_BATTLE_BROS_SPLASH_BROS_H */
