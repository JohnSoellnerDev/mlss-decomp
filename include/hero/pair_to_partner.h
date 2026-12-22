#ifndef GUARD_HERO_PAIR_TO_PARTNER_H
#define GUARD_HERO_PAIR_TO_PARTNER_H

#include "global.h"

struct Actor;

/* The end of Swing Bros. after Luigi has hit the target (the start is in pair_regroup.c). In the advanced form
 * Mario jumps after him and catches him in the air (A), both drop on the target and squash it; pressing A and B
 * in turn then shakes an item out of it. */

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

#endif /* GUARD_HERO_PAIR_TO_PARTNER_H */
