#ifndef GUARD_HERO_PLACE_ACTIONS_H
#define GUARD_HERO_PLACE_ACTIONS_H

#include "global.h"

struct Actor;

/* Bounce Bros. in the advanced form: Mario joins Luigi in the air. B when they land sends each of them against
 * an enemy of his own, with a press for each; without it they jump on the target together. */

void bounce_adv_mario_jump(struct Actor *self);
void bounce_adv_mario_join(struct Actor *self);
void bounce_adv_land(struct Actor *self);
void bounce_adv_joint_jump(struct Actor *self);
void bounce_adv_joint_fly(struct Actor *self);
void bounce_adv_joint_hit(struct Actor *self);
void bounce_adv_split(struct Actor *self);
void bounce_adv_luigi_fly(struct Actor *self);
void bounce_adv_luigi_return(struct Actor *self);
void bounce_adv_luigi_drop(struct Actor *self);
void bounce_adv_mario_aim(struct Actor *self);
void bounce_adv_mario_fly(struct Actor *self);
void bounce_adv_mario_return(struct Actor *self);
void bounce_adv_mario_drop(struct Actor *self);
void bounce_adv_mario_land(struct Actor *self);
void bounce_adv_luigi_land(struct Actor *self);
void bounce_bros_mario_wind_up(struct Actor *self);
void bounce_bros_get_ready(struct Actor *self);
void bounce_bros_luigi_arrive(struct Actor *self);
void bounce_adv_mario_end(struct Actor *self);
void bounce_adv_luigi_end(struct Actor *self);

#endif /* GUARD_HERO_PLACE_ACTIONS_H */
