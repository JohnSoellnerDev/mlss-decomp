#ifndef GUARD_HERO_BROS_NODE_CARRY_H
#define GUARD_HERO_BROS_NODE_CARRY_H

#include "global.h"

struct Actor;

/* The solo hand attacks (gMarioSoloAttacks[2], gLuigiSoloAttacks[2]): Mario's Firebrand and Luigi's
 * Thunderhand. The flame or spark charges over the hero's hand (Actor.link.heroNode); a press once it is full
 * makes a strong hit. */

s32 mario_hand_start(struct Actor *self);
void mario_hand_walk(struct Actor *self);
void mario_hand_raise(struct Actor *self);
void mario_hand_charge(struct Actor *self);
void mario_hand_charged(struct Actor *self);
void mario_hand_weak_throw(struct Actor *self);
void mario_hand_weak_rest(struct Actor *self);
void mario_hand_weak_end(struct Actor *self);
void mario_hand_weak_return(struct Actor *self);
void mario_hand_good_throw(struct Actor *self);
void mario_hand_good_rest(struct Actor *self);
void mario_hand_good_end(struct Actor *self);
void mario_hand_good_return(struct Actor *self);
void mario_hand_good_hit(struct Actor *self);
void mario_hand_weak_hit(struct Actor *self);
s32 luigi_hand_start(struct Actor *self);
void luigi_hand_walk(struct Actor *self);
void luigi_hand_raise(struct Actor *self);
void luigi_hand_charge(struct Actor *self);
void luigi_hand_charged(struct Actor *self);
void luigi_hand_weak_throw(struct Actor *self);
void luigi_hand_weak_rest(struct Actor *self);
void luigi_hand_weak_end(struct Actor *self);
void luigi_hand_weak_return(struct Actor *self);
void luigi_hand_good_throw(struct Actor *self);
void luigi_hand_good_rest(struct Actor *self);
void luigi_hand_good_end(struct Actor *self);
void luigi_hand_good_return(struct Actor *self);
void luigi_hand_good_hit(struct Actor *self);
void luigi_hand_weak_hit(struct Actor *self);

#endif /* GUARD_HERO_BROS_NODE_CARRY_H */
