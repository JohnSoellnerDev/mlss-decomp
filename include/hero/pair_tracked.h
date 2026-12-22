#ifndef GUARD_HERO_PAIR_TRACKED_H
#define GUARD_HERO_PAIR_TRACKED_H

#include "global.h"

struct Actor;

/* Thunder Bros. (gLuigiBrosAttacks[6]): Luigi charges himself (B), jumps off Mario's head at the target (B) and
 * strikes; with a press at the right time he rises above the enemies and strikes them all. When the charge
 * fails, both get the shock. A during the jump starts the advanced form (object_states.c). Luigi's child is the
 * spark, later the glow around him. */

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
void thunder_bros_weak_hit(struct Actor *owner);
void thunder_bros_weak_hop(struct Actor *self);
void thunder_bros_weak_return(struct Actor *self);
void thunder_bros_high_jump(struct Actor *owner);
void thunder_bros_high_rise(struct Actor *owner);
void thunder_bros_fizzled_hit(struct Actor *owner);
void thunder_bros_fizzled_return(struct Actor *self);
void thunder_bros_strike(struct Actor *self);
void thunder_bros_strike_wait(struct Actor *self);
void thunder_bros_strike_all(struct Actor *self);
void thunder_bros_strike_fall(struct Actor *self);
void thunder_bros_strike_return(struct Actor *self);

#endif /* GUARD_HERO_PAIR_TRACKED_H */
