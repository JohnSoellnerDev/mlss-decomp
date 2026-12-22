#ifndef GUARD_HERO_BROS_TIMING_H
#define GUARD_HERO_BROS_TIMING_H

#include "global.h"

struct Actor;

/* Splash Bros. (gMarioBrosAttacks[0]), first part: Mario jumps on Luigi's head and from there high up; Luigi
 * joins him on the B button. The rest is in bros_walk_partner.c. */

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

#endif /* GUARD_HERO_BROS_TIMING_H */
