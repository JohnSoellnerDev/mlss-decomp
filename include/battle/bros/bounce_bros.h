#ifndef GUARD_BATTLE_BROS_BOUNCE_BROS_H
#define GUARD_BATTLE_BROS_BOUNCE_BROS_H

#include "global.h"

struct Actor;

u32 bounce_bros_start(struct Actor *self);

void bounce_bros_line_up(struct Actor *self);
void bounce_bros_wait_mario(struct Actor *self);
void bounce_bros_wind_up(struct Actor *self);
void bounce_bros_jump(struct Actor *self);
void bounce_bros_over_mario(struct Actor *self);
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

#endif /* GUARD_BATTLE_BROS_BOUNCE_BROS_H */
