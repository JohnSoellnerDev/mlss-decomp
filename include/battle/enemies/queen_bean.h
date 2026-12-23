#ifndef GUARD_BATTLE_ENEMIES_QUEEN_BEAN_H
#define GUARD_BATTLE_ENEMIES_QUEEN_BEAN_H

#include "global.h"

struct Actor;

void queen_bean_slow_wave(struct Actor *self);
void queen_bean_slow_wave_spread(struct Actor *self);
void queen_bean_slow_end(struct Actor *self);
u32 queen_bean_slow_start(struct Actor *self);
void queen_bean_slow_raise(struct Actor *self);
void queen_bean_slow_strike(struct Actor *self);
void queen_bean_wave_b_send(struct Actor *self);
void queen_bean_wave_b_spread(struct Actor *self);
void queen_bean_wave_b_end(struct Actor *self);
u32 queen_bean_wave_b_start(struct Actor *self);
void queen_bean_wave_b_raise(struct Actor *self);
void queen_bean_wave_b_strike(struct Actor *self);
void queen_bean_wave_a_send(struct Actor *self);
void queen_bean_wave_a_spread(struct Actor *self);
void queen_bean_wave_a_end(struct Actor *self);
u32 queen_bean_wave_a_start(struct Actor *self);
void queen_bean_wave_a_raise(struct Actor *self);
void queen_bean_wave_a_strike(struct Actor *self);

#endif /* GUARD_BATTLE_ENEMIES_QUEEN_BEAN_H */
