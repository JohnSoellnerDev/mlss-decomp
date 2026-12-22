#ifndef GUARD_SCENE_DIGIT_COUNTER_H
#define GUARD_SCENE_DIGIT_COUNTER_H

#include "global.h"

struct Sprite;

/* Three-digit counter sprites that shake or count down. */

enum CounterEffect
{
    COUNTER_EFFECT_NONE,
    COUNTER_EFFECT_SHAKE, /* the value went down */
    COUNTER_EFFECT_BLINK, /* the value went up */
};

/* A three-digit counter on screen (obj_create_digits, obj_add_value, obj_update_digits). */
struct DigitCounter
{
    struct Sprite *digits[3]; /* hundreds, tens and ones */
    s32 unk0C;
    s32 unk10;
    s32 unk14;
    s32 unk18;
    s32 value;       /* the value shown */
    s32 effect;      /* enum CounterEffect */
    s32 effectTimer; /* frames left of it */
    s32 shake;       /* 0 or 4, the digits move by it - 2 each frame */
    s32 unk2C;
    s32 firstRecord; /* record of digit 0: 0, or 10 for the other colour while blinking */
    s32 blinkTimer;  /* frames until the colour flips */
};

struct DigitCounter *obj_create_digits(struct DigitCounter *counter);
void obj_shake_or_countdown(struct DigitCounter *counter);

#endif /* GUARD_SCENE_DIGIT_COUNTER_H */
