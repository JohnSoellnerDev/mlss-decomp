#ifndef GUARD_BATTLE_BROS_SOLO_HAND_H
#define GUARD_BATTLE_BROS_SOLO_HAND_H

#include "global.h"

struct Actor;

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

#endif /* GUARD_BATTLE_BROS_SOLO_HAND_H */
