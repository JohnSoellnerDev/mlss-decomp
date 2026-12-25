#ifndef GUARD_BATTLE_BROS_SWING_BROS_H
#define GUARD_BATTLE_BROS_SWING_BROS_H

#include "global.h"

struct Actor;

u32 swing_bros_start(struct Actor *self);
void swing_bros_line_up(struct Actor *self);

void swing_bros_wait_luigi(struct Actor *self);
void swing_bros_get_ready(struct Actor *self);
void swing_bros_luigi_run(struct Actor *self);
void swing_bros_grab(struct Actor *self);
void swing_bros_missed_fall(struct Actor *self);
void swing_bros_missed_aim(struct Actor *self);
void swing_bros_missed_hop(struct Actor *self);
void swing_bros_missed_recoil(struct Actor *self);
void swing_bros_missed_return(struct Actor *self);

void swing_bros_spin_start(struct Actor *self);
void swing_bros_spin_slow(struct Actor *self);
void swing_bros_spin_medium(struct Actor *self);
void swing_bros_spin_fast(struct Actor *self);

void swing_bros_slip_throw(struct Actor *self);
void swing_bros_slip_aim(struct Actor *self);
void swing_bros_slip_hop(struct Actor *self);
void swing_bros_slip_hit(struct Actor *self);

void swing_bros_throw_slow(struct Actor *self);
void swing_bros_fly_slow(struct Actor *self);
void swing_bros_throw_medium(struct Actor *self);
void swing_bros_fly_medium(struct Actor *self);
void swing_bros_throw_fast(struct Actor *self);
void swing_bros_fly_fast(struct Actor *self);

void swing_bros_weak_bounce(struct Actor *self);
void swing_bros_weak_land(struct Actor *self);
void swing_bros_weak_return(struct Actor *self);

void swing_adv_jump(struct Actor *self);
void swing_adv_grab(struct Actor *self);
void swing_adv_catch(struct Actor *self);
void swing_adv_hover(struct Actor *self);
void swing_adv_drop(struct Actor *self);
void swing_adv_squash(struct Actor *self);
void swing_adv_weak_hit(struct Actor *self);
void swing_adv_weak_bounce(struct Actor *self);
void swing_adv_weak_return(struct Actor *self);

void swing_adv_shake_start(struct Actor *self);
void swing_adv_shake(struct Actor *self);
void swing_adv_good_bounce(struct Actor *self);
void swing_adv_good_return(struct Actor *self);
void swing_item_jump(struct Actor *self);
void swing_item_fly(struct Actor *self);
void swing_adv_grab_start(struct Actor *self);

void swing_bros_good_hit(struct Actor *self);
void swing_bros_weak_hit(struct Actor *self);
void swing_bros_missed_hit(struct Actor *self);
void swing_bros_missed_fly(struct Actor *self);
void swing_bros_mario_arrive(struct Actor *self);
void swing_item_end(struct Actor *self);
void swing_adv_whirl(struct Actor *self);

#endif /* GUARD_BATTLE_BROS_SWING_BROS_H */
