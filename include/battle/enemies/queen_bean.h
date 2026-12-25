#ifndef GUARD_BATTLE_ENEMIES_QUEEN_BEAN_H
#define GUARD_BATTLE_ENEMIES_QUEEN_BEAN_H

#include "global.h"

struct Actor;

enum QueenBeanAction
{
    QUEEN_BEAN_RAISES_FIST = 4, /* the far one; QUEEN_BEAN_NEAR_ARM added: the near one */
    QUEEN_BEAN_HOLDS_FIST = 5,  /* it trembles */
    QUEEN_BEAN_SWINGS_FIST = 6,
    QUEEN_BEAN_FIST_LANDS = 7,

    QUEEN_BEAN_WAVE_RAISES_FAR_ARM = 12, /* the three pictures of each of her waves */
    QUEEN_BEAN_WAVE_SWINGS_FAR_ARM = 13, /* after the light has gathered in her fist */
    QUEEN_BEAN_WAVE_HITS_FAR_ARM = 14,
    QUEEN_BEAN_WAVE_RAISES_NEAR_ARM = 15,
    QUEEN_BEAN_WAVE_SWINGS_NEAR_ARM = 16,
    QUEEN_BEAN_WAVE_HITS_NEAR_ARM = 17,
    QUEEN_BEAN_WAVE_RAISES_ARMS = 18,
    QUEEN_BEAN_WAVE_SWINGS_ARMS = 19,
    QUEEN_BEAN_WAVE_HITS_ARMS = 20,

    QUEEN_BEAN_AIMS_AT_MARIO = 21, /* with hanging arms */
    QUEEN_BEAN_AIMS_AT_LUIGI = 22,
    QUEEN_BEAN_DRAWS_BREATH = 23,
    QUEEN_BEAN_SPITS_BEAN = 24,
    QUEEN_BEAN_WALKS = 25
};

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
