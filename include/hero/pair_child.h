#ifndef GUARD_HERO_PAIR_CHILD_H
#define GUARD_HERO_PAIR_CHILD_H

#include "global.h"

struct Actor;

/* Fire Bros. (gMarioBrosAttacks[6]): Mario loads fireballs by mashing A and throws them to Luigi, who hammers
 * them at the target (B); without any, or when Luigi misses, his backside catches fire and he runs into the
 * target. In the advanced form Mario stands behind the target, catches the balls Luigi hits (A) and throws them
 * back, so that they pile up to one big ball, which he hammers down on the target (A). Mario's child is the
 * newest ball; the *_ball_* states belong to a ball (self), the others to Mario. */

void fire_bros_wait_luigi(struct Actor *self);
void fire_bros_light(struct Actor *self);
void fire_bros_get_ready(struct Actor *self);
void fire_bros_load(struct Actor *self);
void fire_bros_unloaded_hop(struct Actor *self);
void fire_bros_unloaded_catch(struct Actor *self);
void fire_bros_unloaded_burn(struct Actor *self);
void fire_bros_unloaded_run(struct Actor *self);
void fire_bros_unloaded_hit(struct Actor *self);
void fire_bros_unloaded_return(struct Actor *self);
void fire_bros_throw(struct Actor *self);
void fire_bros_strike(struct Actor *self);
void fire_bros_missed_burn(struct Actor *self);
void fire_bros_missed_run(struct Actor *self);
void fire_bros_missed_hit(struct Actor *self);
void fire_bros_missed_return(struct Actor *self);
void fire_bros_ball_swing(struct Actor *self);
void fire_bros_ball_launch(struct Actor *self);
void fire_bros_ball_fly(struct Actor *self);
void fire_adv_ball_join(struct Actor *self);
void fire_adv_ball_rest(struct Actor *self);
void fire_adv_start(struct Actor *self);
void fire_adv_land(struct Actor *self);
void fire_adv_throw(struct Actor *self);
void fire_adv_strike(struct Actor *self);
void fire_adv_missed_burn(struct Actor *self);
void fire_adv_missed_fall(struct Actor *self);
void fire_adv_missed_return(struct Actor *self);
void fire_adv_missed_ball_launch(struct Actor *self);
void fire_adv_missed_ball_hit(struct Actor *self);
void fire_adv_ball_swing(struct Actor *self);
void fire_adv_ball_launch(struct Actor *self);
void fire_adv_ball_fly(struct Actor *self);
void fire_adv_jump_on_luigi(struct Actor *self);
void fire_adv_jump_to_ball(struct Actor *self);
void fire_adv_final_swing(struct Actor *self);
void fire_adv_weak_hang(struct Actor *self);
void fire_adv_weak_fall(struct Actor *self);
void fire_adv_weak_return(void);
void fire_adv_weak_ball_drop(struct Actor *self);
void fire_adv_weak_ball_bounce(struct Actor *self);
void fire_adv_weak_ball_hit(struct Actor *self);
void fire_adv_good_strike(struct Actor *self);
void fire_adv_good_hang(struct Actor *self);
void fire_adv_good_fall(struct Actor *self);
void fire_adv_good_return(void);
void fire_adv_good_ball_launch(struct Actor *self);
void fire_adv_good_ball_hit(struct Actor *self);
void fire_bros_ball_end(struct Actor *self);
void fire_adv_missed_ball_end(struct Actor *self);
void fire_adv_ball_rest_wait(struct Actor *self);
void fire_adv_ball_grown(struct Actor *self);
void fire_adv_ball_reach_mario(struct Actor *self);
void fire_bros_missed_stop(struct Actor *self);
void fire_bros_unloaded_stop(struct Actor *self);
void fire_bros_mario_arrive(struct Actor *self);

#endif /* GUARD_HERO_PAIR_CHILD_H */
