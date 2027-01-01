#ifndef GUARD_BATTLE_ENEMIES_CACKLETTA_SOUL_HANDS_H
#define GUARD_BATTLE_ENEMIES_CACKLETTA_SOUL_HANDS_H

#include "global.h"

struct Actor;

#define SLOT_RIGHT_HAND 2
#define SLOT_LEFT_HAND  3
#define BALL_LEFT_EDGE  -32

/* Which hands attack: enemyState of the heart */
enum SoulHands
{
    SOUL_HAND_RIGHT = 1,
    SOUL_HAND_LEFT = 2,
    SOUL_HANDS_BOTH = 3
};

/* The heart only draws itself together a little. */
enum SoulHeartAction
{
    HEART_CALLS_HANDS = 27,
    HEART_WAITS_FOR_HANDS = 28,
    HEART_DISMISSES_HANDS = 29,
    HEART_CHARGES_BALL = 30,
    HEART_SPITS_BALL = 31
};

/* A fist in all of them except where its claws strike */
enum SoulHandAction
{
    SOUL_HAND_FLIES_TO_CHANGE = 2, /* at the other bro first */
    SOUL_HAND_FLIES = 3,
    SOUL_HAND_AIMS = 4,
    SOUL_HAND_STRIKES = 5,
    SOUL_HAND_CLOSES = 6,
    SOUL_HAND_FLIES_HOME = 7
};

enum SoulBallAction
{
    SOUL_BALL_APPEARS = 0,
    SOUL_BALL_FLIES = 1,
    SOUL_BALL_BURSTS = 3
};

enum SoulHandEffect
{
    EFFECT_SOUL_HAND_HIT = 0x1B58,     /* an Actor.hitEffect */
    EFFECT_SOUL_HAND_STRIKES = 0x2ABF, /* the map shakes */
    EFFECT_SOUL_BALL_CHARGES = 0x2AE3, /* it gets dark */
    EFFECT_SOUL_BALL_APPEARS = 0x2AED, /* blue lightning, the map shakes */
    EFFECT_SOUL_BALL_HIT = 0x2AFB,
    EFFECT_SOUL_BALL_HITS_HERO = 0x2B03
};

void soul_hands_appear(Actor *obj);
void soul_hand_strike(Actor *obj);

void soul_ball_charge(Actor *obj);
s32 soul_ball_on_hammer(Actor *obj, Actor *bro, s32 face);
void soul_ball_fly(Actor *obj);

s32 soul_hand_on_hammer(Actor *obj, Actor *partner, s32 face);
s32 soul_hand_on_touch(Actor *obj, Actor *partner, s32 face);
void soul_hand_partner_falls(Actor *bro);
void soul_hand_bro_falls(Actor *bro);
void soul_hand_go_home(Actor *obj);
void soul_hand_strike_over(Actor *obj);
void soul_hand_rest(Actor *obj);
void soul_hand_fly_to_bro(Actor *obj);
void soul_hands_sync(Actor *obj);

bool soul_ball_start(Actor *obj);
bool soul_hands_start_left(Actor *obj);
bool soul_hands_start_right(Actor *obj);
bool soul_hands_start_both(Actor *obj);

void soul_ball_launch(Actor *obj);

extern const u32 gSoulBallSpeeds[];

#endif /* GUARD_BATTLE_ENEMIES_CACKLETTA_SOUL_HANDS_H */
