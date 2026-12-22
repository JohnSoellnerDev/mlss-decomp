#ifndef GUARD_HERO_BROS_TIMING_H
#define GUARD_HERO_BROS_TIMING_H

#include "global.h"

struct Actor;

/* Splash Bros. (gMarioBrosAttacks[0]), first part: Mario jumps on Luigi's head and from there high up; Luigi
 * joins him on the B button. The rest is in bros_walk_partner.c. */

s32 splash_bros_start(struct Actor *body);
void splash_bros_line_up(struct Actor *body);
void splash_bros_wait_luigi(struct Actor *body);
void splash_bros_wind_up(struct Actor *body);
void splash_bros_leap(struct Actor *body);
void splash_bros_land_on_luigi(struct Actor *body);
void splash_bros_spring(struct Actor *body);
void splash_bros_low_drop(struct Actor *body);
void splash_bros_low_return(struct Actor *obj);
void splash_bros_soar(struct Actor *body);
void splash_bros_reach_top(struct Actor *body);
void splash_bros_glide(struct Actor *body);
void splash_bros_over_target(struct Actor *body);
void splash_bros_solo_dive_start(struct Actor *body);
void splash_bros_solo_dive(struct Actor *body);
void splash_bros_solo_return(struct Actor *body);
void splash_bros_luigi_walk(struct Actor *body);

#endif /* GUARD_HERO_BROS_TIMING_H */
