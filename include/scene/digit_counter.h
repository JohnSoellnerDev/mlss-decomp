#ifndef GUARD_SCENE_DIGIT_COUNTER_H
#define GUARD_SCENE_DIGIT_COUNTER_H

#include "global.h"

struct Sprite;

/* The diamond counter of the mine cart game: three digits that shake when the count drops and blink when it
 * rises. */

enum CounterEffect
{
    COUNTER_EFFECT_NONE,
    COUNTER_EFFECT_SHAKE, /* the value went down */
    COUNTER_EFFECT_BLINK, /* the value went up */
};

#define COUNTER_DIGITS_BLINK 10 /* animation of digit 0 in the other colour */

/* A three-digit counter on screen (cart_counter_init, cart_counter_add, cart_counter_show). */
struct CartCounter
{
    struct Sprite *digits[3]; /* hundreds, tens and ones */
    u8 fillerC[8];
    s32 x; /* 24.8 (nothing reads it) */
    s32 y;
    s32 value;       /* the value shown */
    s32 effect;      /* enum CounterEffect */
    s32 effectTimer; /* frames left of it */
    s32 shake;       /* 0 or 4, the digits move by it - 2 each frame */
    s32 framesShown; /* nothing reads it */
    s32 firstRecord; /* animation of digit 0: 0, or COUNTER_DIGITS_BLINK */
    s32 blinkTimer;  /* frames until the colour flips */
};

struct CartCounter *cart_counter_init(struct CartCounter *counter);
void cart_counter_update(struct CartCounter *counter);

#endif /* GUARD_SCENE_DIGIT_COUNTER_H */
