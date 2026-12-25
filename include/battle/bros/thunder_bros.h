#ifndef GUARD_BATTLE_BROS_THUNDER_BROS_H
#define GUARD_BATTLE_BROS_THUNDER_BROS_H

#include "global.h"

struct Actor;

u32 thunder_bros_start(struct Actor *self);
void thunder_bros_line_up(struct Actor *self);
void thunder_bros_wait_mario(struct Actor *self);

void thunder_bros_spark(struct Actor *self);
void thunder_bros_charge(struct Actor *self);
void thunder_bros_missed_touch(struct Actor *self);
void thunder_bros_missed_hit(struct Actor *self);
void thunder_bros_missed_return(struct Actor *self);

void thunder_bros_glow(struct Actor *self);
void thunder_bros_jump_on_mario(struct Actor *self);
void thunder_bros_mario_fall(struct Actor *self);
void thunder_bros_mario_bounce(struct Actor *self);
void thunder_bros_weak_hit(struct Actor *self);
void thunder_bros_weak_hop(struct Actor *self);
void thunder_bros_weak_return(struct Actor *self);

void thunder_bros_high_jump(struct Actor *self);
void thunder_bros_high_rise(struct Actor *self);
void thunder_bros_fizzled_hit(struct Actor *self);
void thunder_bros_fizzled_return(struct Actor *self);
void thunder_bros_strike(struct Actor *self);
void thunder_bros_strike_wait(struct Actor *self);
void thunder_bros_strike_all(struct Actor *self);
void thunder_bros_strike_fall(struct Actor *self);
void thunder_bros_strike_return(struct Actor *self);

void thunder_adv_start(struct Actor *self);
void thunder_adv_wait_mario(struct Actor *self);
void thunder_adv_swing(struct Actor *self);

void thunder_adv_weak_start(struct Actor *self);
void thunder_adv_weak_hit(struct Actor *self);
void thunder_adv_weak_wait(struct Actor *self);
void thunder_adv_weak_return(struct Actor *self);
void thunder_adv_bat(struct Actor *self);
void thunder_adv_bat_wait(struct Actor *self);
void thunder_adv_launch(struct Actor *self);
void thunder_adv_fly(struct Actor *self);
void thunder_adv_toss_rise(struct Actor *self);

void thunder_adv_toss_fly(struct Actor *self);
void thunder_adv_toss_return(struct Actor *self);
void thunder_adv_enemy_tossed(struct Actor *self);
void thunder_adv_blast(struct Actor *self);
void thunder_adv_blast_hop(struct Actor *self);
void thunder_adv_blast_land(struct Actor *self);
void thunder_adv_blast_return(struct Actor *self);

void thunder_adv_enemy_blasted(struct Actor *self);
void thunder_adv_blasted_land(struct Actor *self);
void thunder_adv_tossed_land(struct Actor *self);

void thunder_adv_luigi_lands(struct Actor *obj);
void thunder_bros_luigi_back(struct Actor *obj);

#endif /* GUARD_BATTLE_BROS_THUNDER_BROS_H */
