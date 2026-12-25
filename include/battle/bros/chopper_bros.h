#ifndef GUARD_BATTLE_BROS_CHOPPER_BROS_H
#define GUARD_BATTLE_BROS_CHOPPER_BROS_H

#include "global.h"

struct Actor;

s32 chopper_bros_start(struct Actor *self);
void chopper_bros_line_up(struct Actor *self);
void chopper_bros_wait_luigi(struct Actor *self);
void chopper_bros_raise_hammer(struct Actor *self);
void chopper_bros_hammer_luigi(struct Actor *self);
void chopper_bros_missed_start(struct Actor *self);
void chopper_bros_missed_dash(struct Actor *self);
void chopper_bros_missed_hit(struct Actor *self);
void chopper_bros_missed_recoil(struct Actor *self);
void chopper_bros_missed_return(struct Actor *self);
void chopper_bros_bury_luigi(struct Actor *self);

void chopper_bros_jump(struct Actor *self);

void chopper_bros_fly(struct Actor *self);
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
void chopper_adv_luigi_leave(struct Actor *self);
void chopper_adv_luigi_come_home(struct Actor *self);

void chopper_bros_whirl_start(struct Actor *self);
void chopper_bros_whirl_down(struct Actor *self);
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

void chopper_adv_target_launch(struct Actor *self);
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

#endif /* GUARD_BATTLE_BROS_CHOPPER_BROS_H */
