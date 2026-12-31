#ifndef GUARD_BATTLE_ENEMIES_QUEEN_BEAN_H
#define GUARD_BATTLE_ENEMIES_QUEEN_BEAN_H

#include "global.h"

struct Actor;

enum QueenBeanWaveEffect
{
    EFFECT_QUEEN_BEAN_LIGHT_FAR_ARM = 0x2811, /* light gathers in the raised fist */
    EFFECT_QUEEN_BEAN_LIGHT_NEAR_ARM = 0x2829,
    EFFECT_QUEEN_BEAN_LIGHT_ARMS = 0x2841,
    EFFECT_QUEEN_BEAN_HITS_FAR_ARM = 0x28AD, /* a flash on the ground, the map shakes */
    EFFECT_QUEEN_BEAN_HITS_NEAR_ARM = 0x28C6,
    EFFECT_QUEEN_BEAN_HITS_ARMS = 0x28DF
};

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

u32 queen_bean_slow_start(struct Actor *self);

u32 queen_bean_wave_b_start(struct Actor *self);

u32 queen_bean_wave_a_start(struct Actor *self);

#endif /* GUARD_BATTLE_ENEMIES_QUEEN_BEAN_H */
