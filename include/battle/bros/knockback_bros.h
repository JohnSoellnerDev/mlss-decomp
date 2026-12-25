#ifndef GUARD_BATTLE_BROS_KNOCKBACK_BROS_H
#define GUARD_BATTLE_BROS_KNOCKBACK_BROS_H

#include "global.h"

struct Actor;

u32 knockback_bros_start(struct Actor *self);
void knockback_bros_line_up(struct Actor *self);

void knockback_bros_wait_mario(struct Actor *self);
void knockback_bros_get_ready(struct Actor *self);
void knockback_bros_raise_hammer(struct Actor *self);
void knockback_bros_hammer_mario(struct Actor *self);

void knockback_bros_missed_start(struct Actor *self);
void knockback_bros_missed_swing(struct Actor *self);
void knockback_bros_missed_push(struct Actor *self);
void knockback_bros_missed_hit(struct Actor *self);
void knockback_bros_missed_recoil(struct Actor *self);
void knockback_bros_missed_fall(struct Actor *self);
void knockback_bros_missed_return(struct Actor *self);

void knockback_bros_strike(struct Actor *self);
void knockback_bros_strike_wait(struct Actor *self);
void knockback_bros_flatten(struct Actor *self);
void knockback_bros_swing(struct Actor *self);
void knockback_bros_bat(struct Actor *self);
void knockback_bros_weak_hit(struct Actor *self);
void knockback_bros_weak_land(struct Actor *self);
void knockback_bros_weak_return(struct Actor *self);

void knockback_adv_start(struct Actor *self);
void knockback_adv_swing(struct Actor *self);
void knockback_adv_bat(struct Actor *self);
void knockback_adv_weak_hit(struct Actor *self);
void knockback_adv_weak_land(struct Actor *self);
void knockback_adv_weak_return(struct Actor *self);

void knockback_bros_shoot(struct Actor *self);
void knockback_bros_fly(struct Actor *self);
void knockback_bros_fly_on(struct Actor *self);
void knockback_bros_land(struct Actor *self);
void knockback_bros_return(struct Actor *self);

void knockback_adv_shoot(struct Actor *self);
void knockback_adv_fly(struct Actor *self);
void knockback_adv_fly_on(struct Actor *self);
void knockback_adv_short_recoil(struct Actor *self);
void knockback_adv_short_land(struct Actor *self);
void knockback_adv_short_return(struct Actor *self);

void knockback_adv_kick(struct Actor *self);
void knockback_adv_rebound(struct Actor *self);
void knockback_adv_bat_back(struct Actor *self);
void knockback_adv_drop_return(struct Actor *self);
void knockback_adv_shoot_again(struct Actor *self);
void knockback_adv_shoot_wait(struct Actor *self);
void knockback_adv_fly_again(struct Actor *self);
void knockback_adv_fly_on_again(struct Actor *self);
void knockback_adv_finish_recoil(struct Actor *self);
void knockback_adv_finish_land(struct Actor *self);
void knockback_adv_finish_return(struct Actor *self);
void knockback_adv_finish(struct Actor *self);
void knockback_adv_draw_back(struct Actor *self);

void knockback_bros_weak_fly(struct Actor *self);
void knockback_bros_draw_back(struct Actor *self);
void knockback_bros_missed_land(struct Actor *self);
void knockback_bros_luigi_arrive(struct Actor *self);

#endif /* GUARD_BATTLE_BROS_KNOCKBACK_BROS_H */
