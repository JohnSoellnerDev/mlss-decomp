#ifndef GUARD_HERO_PAIR_ARRIVE_H
#define GUARD_HERO_PAIR_ARRIVE_H

#include "global.h"

struct Actor;

/* Bounce Bros. (gLuigiBrosAttacks[0]): Luigi jumps on Mario's head and from there on the target. B on Mario's
 * head makes it a high jump; A at the top of that lets Mario jump after him and both dive together. A instead
 * of B on Mario's head starts the advanced form (place_actions.c). */

u32 bounce_bros_start(struct Actor *self);
void bounce_bros_line_up(struct Actor *self);
void bounce_bros_wait_mario(struct Actor *self);
void bounce_bros_wind_up(struct Actor *self);
void bounce_bros_jump(struct Actor *self);
void bounce_bros_over_mario(struct Actor *owner);
void bounce_bros_weak_land(struct Actor *self);
void bounce_bros_low_jump(struct Actor *self);
void bounce_bros_low_fly(struct Actor *self);
void bounce_bros_good_drop(struct Actor *self);
void bounce_bros_good_land(struct Actor *self);
void bounce_bros_high_jump(struct Actor *self);
void bounce_bros_high_rise(struct Actor *self);
void bounce_bros_high_fall(struct Actor *self);
void bounce_bros_mario_jump(struct Actor *self);
void bounce_bros_mario_join(struct Actor *self);
void bounce_bros_joint_dive(struct Actor *self);
void bounce_bros_joint_fall(struct Actor *self);
void bounce_bros_joint_return(struct Actor *self);

#endif /* GUARD_HERO_PAIR_ARRIVE_H */
