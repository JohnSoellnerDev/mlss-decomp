#ifndef GUARD_HERO_SPRITE_FX_H
#define GUARD_HERO_SPRITE_FX_H

#include "global.h"

struct Actor;

/* Chopper Bros. from Mario's jump on. Before he lands, B makes Luigi pop up under him, and Mario whirls over
 * the target with his hammer; A sends Luigi on under the enemy instead (advanced form): he throws it up, and
 * Mario hammers him down again in time for the next throw. The start of Knockback Bros. follows; the rest of it
 * is in jitter_place.c. */

void chopper_bros_jump(struct Actor *self);
void chopper_bros_fly(struct Actor *owner);
void chopper_bros_weak_swing(struct Actor *self);
void chopper_bros_weak_hit(struct Actor *self);
void chopper_bros_weak_recoil(struct Actor *self);
void chopper_bros_weak_return(struct Actor *self);
void chopper_bros_luigi_hop(struct Actor *self);
void chopper_bros_luigi_return(struct Actor *self);
void chopper_bros_lift_off(struct Actor *self);
void chopper_bros_rise(struct Actor *self);
void chopper_bros_short_fall(struct Actor *self);
void chopper_bros_short_return(struct Actor *self);
void chopper_bros_luigi_pop_out(struct Actor *self);
void chopper_bros_luigi_hop_off(struct Actor *self);
void chopper_adv_start(struct Actor *self);
void chopper_adv_send_luigi(struct Actor *self);
void chopper_adv_burrow(struct Actor *self);
void chopper_adv_weak_hit(struct Actor *self);
void chopper_adv_weak_recoil(struct Actor *self);
void chopper_adv_weak_land(struct Actor *self);
void chopper_adv_weak_return(struct Actor *self);
void chopper_adv_luigi_leave(struct Actor *owner);
void chopper_adv_luigi_come_home(struct Actor *self);
void chopper_bros_whirl_start(struct Actor *owner);
void chopper_bros_whirl_down(struct Actor *owner);
void chopper_bros_whirl(struct Actor *self);
void chopper_bros_whirl_land(struct Actor *self);
void chopper_bros_whirl_return(struct Actor *self);
void chopper_adv_pop_up(struct Actor *self);
void chopper_adv_push(struct Actor *self);
void chopper_adv_luigi_jump(struct Actor *self);
void chopper_adv_hammer_luigi(struct Actor *self);
void chopper_adv_stop(struct Actor *self);
void chopper_adv_stop_land(struct Actor *self);
void chopper_adv_stop_return(struct Actor *self);
void chopper_adv_target_launch(struct Actor *joined);
void chopper_adv_luigi_walk_off(struct Actor *self);
void chopper_adv_bury_luigi(struct Actor *self);
void chopper_adv_sink(struct Actor *self);
void chopper_adv_pick_delay(struct Actor *self);
void chopper_adv_wait_fall(struct Actor *self);
void chopper_adv_wait_press(struct Actor *self);
void chopper_adv_slip(struct Actor *self);
void chopper_adv_slip_catch(struct Actor *self);
void chopper_adv_slip_carry(struct Actor *self);
void chopper_adv_slip_jump_off(struct Actor *self);
void chopper_adv_slip_dig_out(struct Actor *self);
void chopper_adv_pop_up_again(struct Actor *self);
void chopper_adv_push_again(struct Actor *self);
void chopper_adv_luigi_jump_again(struct Actor *self);
void chopper_adv_hammer_again(struct Actor *self);
void chopper_adv_mario_return(struct Actor *self);
void chopper_adv_finish(struct Actor *self);
void chopper_adv_luigi_stop(struct Actor *self);
void chopper_adv_target_fly(struct Actor *self);
void chopper_adv_luigi_look_out(struct Actor *self);
void chopper_bros_luigi_land(struct Actor *self);
void chopper_bros_short_land(struct Actor *self);
void chopper_bros_luigi_dig_out(struct Actor *self);
void chopper_bros_wait_buried(struct Actor *self);
void chopper_bros_missed_land(struct Actor *self);
void chopper_bros_get_ready(struct Actor *self);
void chopper_bros_mario_arrive(struct Actor *self);
void chopper_adv_target_land(struct Actor *self);
u32 knockback_bros_start(struct Actor *self);
void knockback_bros_line_up(struct Actor *self);

#endif /* GUARD_HERO_SPRITE_FX_H */
