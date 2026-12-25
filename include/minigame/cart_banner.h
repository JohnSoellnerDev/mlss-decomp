#ifndef GUARD_MINIGAME_CART_BANNER_H
#define GUARD_MINIGAME_CART_BANNER_H

#include "global.h"
#include "struct/sprite.h"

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

#define SOUND_CART_START 0x4B

enum CartTitleState
{
    TITLE_NONE,
    TITLE_SLIDE_IN,
    TITLE_HOLD,
    TITLE_SLIDE_OUT,
};

/* What cart_title_update returns */
enum CartTitleEvent
{
    TITLE_BUSY = 0,
    TITLE_GONE = 2,
    TITLE_LEAVES = 3, /* it was held long enough: the level starts */
};

/* The title that slides in from the left at the start of a level, holds, then slides out to the right
   (cart_title_update); cart_title_start creates its sprite. Positions and speeds are 8.8. */
struct CartTitle
{
    s16 timer; /* frames it has held */
    u8 filler02[2];
    struct Sprite *sprite;
    s16 state; /* enum CartTitleState */
    u8 filler0A[2];

    s32 x;
    s32 y;
    s32 speed;
    s32 speedY;
    s32 accel;
};

u32 cart_title_update(struct CartTitle *title);
void cart_title_start(struct CartTitle *title);

#endif /* GUARD_MINIGAME_CART_BANNER_H */
