#ifndef GUARD_HERO_BROS_PAIR_MEET_H
#define GUARD_HERO_BROS_PAIR_MEET_H

#include "global.h"

struct Actor;
struct Actor;

/* The solo hammer attacks of Mario and Luigi (gMarioSoloAttacks[1], gLuigiSoloAttacks[1]): the hero walks up to
 * the target, holds the hammer up and swings it on the button. */

u32 mario_hammer_start(struct Actor *self);
void mario_hammer_walk(struct Actor *self);
void mario_hammer_arrive(struct Actor *self);
void mario_hammer_raised(struct Actor *self);
void mario_hammer_hold(struct Actor *self);
void mario_hammer_wait_press(struct Actor *self);
void mario_hammer_weak_hit(struct Actor *self);
void mario_hammer_weak_rest(struct Actor *self);
void mario_hammer_weak_end(struct Actor *self);
void mario_hammer_weak_return(struct Actor *self);
void mario_hammer_good_swing(struct Actor *self);
void mario_hammer_good_hit(struct Actor *self);
void mario_hammer_good_rest(struct Actor *self);
void mario_hammer_good_end(struct Actor *self);
void mario_hammer_good_return(struct Actor *self);
void mario_hammer_good_put_away(struct Actor *self);
void mario_hammer_raise(struct Actor *self);
u32 luigi_hammer_start(struct Actor *self);
void luigi_hammer_walk(struct Actor *self);
void luigi_hammer_arrive(struct Actor *self);
void luigi_hammer_raised(struct Actor *self);
void luigi_hammer_hold(struct Actor *self);
void luigi_hammer_wait_press(struct Actor *self);
void luigi_hammer_weak_hit(struct Actor *self);
void luigi_hammer_weak_rest(struct Actor *self);
void luigi_hammer_weak_end(struct Actor *self);
void luigi_hammer_weak_return(struct Actor *self);
void luigi_hammer_good_swing(struct Actor *self);
void luigi_hammer_good_hit(struct Actor *self);
void luigi_hammer_good_rest(struct Actor *self);
void luigi_hammer_good_end(struct Actor *self);
void luigi_hammer_good_return(struct Actor *self);
void luigi_hammer_good_put_away(struct Actor *self);
void luigi_hammer_raise(struct Actor *self);

#endif /* GUARD_HERO_BROS_PAIR_MEET_H */
