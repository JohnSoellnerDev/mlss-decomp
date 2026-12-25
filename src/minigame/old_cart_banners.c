/* The earlier mine cart game: the counter and four banners of letters that turn or slide. */

#include "global.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "minigame/old_cart_banners.h"
#include "minigame/old_cart_game.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "system/ram_routines.h"

struct Sprite;

/* Animations of SPRITE_CART_BANNERS: the first of the letters of each banner */
#define OLD_ANIM_CLEARED     5
#define OLD_ANIM_LEVEL_CLEAR 10

/* The letters of a banner appear one after the other. */
#define BANNER_Y          60
#define BANNER_PART_DELAY 5

/* The animation of the digit 0 */
#define SCORE_DIGIT_RECORD 0xA

/* A place outside the screen */
#define SPRITE_OFFSCREEN 0xFFF0

/* OldCartTitle.state */
enum OldCartTitleState
{
    TITLE_SLIDE_IN,
    TITLE_HOLD,
    TITLE_SLIDE_OUT,
};

/* OldCartFinalBanner.state */
enum OldCartFinalBannerState
{
    SPIN_WAIT,
    SPIN_TURN,
};

struct OldCartCounter *old_cart_counter_init(struct OldCartCounter *counter)
{
    s32 i;

    counter->value = 0;

    for (i = 3; i > 0; i--)
        counter->digits[i - 1] = NULL;

    counter->effect = SCORE_EFFECT_NONE;
    counter->effectTimer = 0;
    counter->shake = 0;
    counter->swingPhase = 0;
    counter->markerX = PIXELS(232);
    counter->markerY = PIXELS(20);

    for (i = 0; i < 3; i++)
    {
        counter->digits[i] = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
        sprite_set_anim(counter->digits[i], SCORE_DIGIT_RECORD, -1, NULL, 0);
        sprite_turn_on(counter->digits[i]);
        counter->digits[i]->x = 216 + i * 8;
        counter->digits[i]->y = 16;
    }

    counter->marker = sprite_new(4, SPRITE_CART_OBJS, 0, -1, -1, -1, -1);
    sprite_set_anim(counter->marker, CART_ANIM_DIAMOND_TAKEN, -1, NULL, 0);
    sprite_turn_on(counter->marker);
    counter->marker->x = SPRITE_OFFSCREEN;
    counter->marker->y = SPRITE_OFFSCREEN;

    return counter;
}

/* Shows the number of diamonds and runs the effect that shows a change of it. */
void old_cart_counter_update(struct OldCartCounter *counter)
{
    s32 i;
    struct Sprite *hundreds;
    struct Sprite *tens;
    struct Sprite *ones;
    s16 value;
    s32 digit;
    s32 x;

    value = counter->value;
    digit = (s16)(value / 100);
    hundreds = counter->digits[0];
    if (digit != hundreds->anim - SCORE_DIGIT_RECORD)
        sprite_set_anim(hundreds, digit + SCORE_DIGIT_RECORD, 0, NULL, 0);

    value = counter->value;
    digit = (s16)(value / 10);
    tens = counter->digits[1];
    if (digit != tens->anim - SCORE_DIGIT_RECORD)
        sprite_set_anim(tens, (s16)(digit % 10) + SCORE_DIGIT_RECORD, 0, NULL, 0);

    value = counter->value;
    digit = (s16)(value % 10);
    ones = counter->digits[2];
    if (digit != ones->anim - SCORE_DIGIT_RECORD)
        sprite_set_anim(ones, digit + SCORE_DIGIT_RECORD, 0, NULL, 0);

    switch (counter->effect)
    {
    case SCORE_EFFECT_NONE:
        break;

    case SCORE_EFFECT_SHAKE:
        if (--counter->effectTimer == 0)
        {
            counter->effect = SCORE_EFFECT_NONE;
        }
        else
        {
            counter->marker->x = SPRITE_OFFSCREEN;
            counter->marker->y = SPRITE_OFFSCREEN;
            counter->shake = 4 - counter->shake;

            for (i = 0; i < 3; i++)
                counter->digits[i]->x += counter->shake - 2;
        }
        break;

    case SCORE_EFFECT_SWING:
        if (--counter->effectTimer == 0)
        {
            counter->marker->x = SPRITE_OFFSCREEN;
            counter->marker->y = SPRITE_OFFSCREEN;
            counter->effect = SCORE_EFFECT_NONE;
        }
        else
        {
            counter->swingPhase++;
            x = counter->markerX;
            x = x + COSINE(counter->swingPhase) * 8;
            counter->marker->x = x >> 8;
            counter->marker->y = counter->markerY >> 8;
        }
        break;
    }
}

/* Turns a part of a banner once around its upright axis when its delay is over; it appears by that. */
#define TURN_PART(banner, i)                                            \
    if ((s16)--(banner)->delay[i] <= 0 && (s16)(banner)->shown[i] == 0) \
    {                                                                   \
        (banner)->phase[i] += 4;                                        \
        turn = COSINE((banner)->phase[i]);                              \
        if (turn != 0)                                                  \
            width = turn;                                               \
        else                                                            \
            width = 10;                                                 \
                                                                        \
        (banner)->parts[i]->scaleX = width;                             \
                                                                        \
        if ((s16)(banner)->phase[i] > 256)                              \
        {                                                               \
            (banner)->shown[i] = 1;                                     \
            (banner)->parts[i]->scaleX = FIXED(1);                      \
        }                                                               \
    }

/* The same as one statement */
#define TURN_BANNER_PART(banner, i) \
    do                              \
    {                               \
        TURN_PART(banner, i)        \
    } while (0)

struct OldCartPopBanner *old_cart_pop_banner_init(struct OldCartPopBanner *banner)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        banner->parts[i] = sprite_new(4, SPRITE_CART_BANNERS, 0, -1, -1, -1, -1);
        sprite_set_anim(banner->parts[i], i, -1, NULL, 0);
        banner->parts[i]->x = 88 + i * 16;
        banner->parts[i]->y = BANNER_Y;
        banner->shown[i] = 0;
        banner->delay[i] = i * BANNER_PART_DELAY;

        banner->phase[i] = 0;
    }

    banner->timer = 150;
    banner->unused = 0;
    return banner;
}

s32 old_cart_pop_banner_update(struct OldCartPopBanner *banner)
{
    s32 i;
    s16 turn;
    u16 width;

    if (--banner->timer < 0)
    {
        for (i = 0; i < 5; i++)
            sprite_turn_off(banner->parts[i]);

        return BANNER_GONE;
    }

    for (i = 0; i < 5; i++)
        TURN_BANNER_PART(banner, i);

    return BANNER_BUSY;
}

struct OldCartTitle *old_cart_title_init(struct OldCartTitle *banner)
{
    s32 i;

    banner->accel = 30;
    banner->x = -PIXELS(32);
    banner->y = PIXELS(60);
    banner->speed = SQRT(banner->accel * PIXELS(SCREEN_WIDTH));
    banner->speedY = 0;

    for (i = 0; i < 5; i++)
    {
        banner->parts[i] = sprite_new(4, SPRITE_CART_BANNERS, 0, -1, -1, -1, -1);
        sprite_set_anim(banner->parts[i], i, -1, NULL, 0);
        banner->parts[i]->x = (banner->x >> 8) + i * 16;
        banner->parts[i]->y = banner->y >> 8;
        banner->shown[i] = 0;
        banner->delay[i] = i * BANNER_PART_DELAY;

        banner->phase[i] = 0;
    }

    banner->timer = 0;
    banner->state = SPIN_WAIT;
    return banner;
}

/* The title slides in ever more slowly until it stands, waits a second and leaves faster and faster. */
s32 old_cart_title_update(struct OldCartTitle *banner)
{
    s32 i;

    switch (banner->state)
    {
    case TITLE_SLIDE_IN:
        banner->speed -= banner->accel;
        banner->x += banner->speed;

        for (i = 0; i < 5; i++)
            banner->parts[i]->x = (banner->x >> 8) + i * 16;

        if (banner->speed < 0)
        {
            banner->timer = 0;
            banner->state = TITLE_HOLD;
        }

        return BANNER_BUSY;

    case TITLE_HOLD:
        if (++banner->timer >= 60)
        {
            banner->timer = 0;
            banner->state = TITLE_SLIDE_OUT;
            return BANNER_LEAVING;
        }

        return BANNER_BUSY;

    case TITLE_SLIDE_OUT:
        banner->speed += banner->accel;
        banner->x += banner->speed;

        for (i = 0; i < 5; i++)
            banner->parts[i]->x = (banner->x >> 8) + i * 16;

        if (banner->x >= PIXELS(SCREEN_WIDTH))
        {
            for (i = 0; i < 5; i++)
                sprite_turn_off(banner->parts[i]);

            return BANNER_GONE;
        }

        return BANNER_BUSY;
    }

    return BANNER_BUSY;
}

struct OldCartEndBanner *old_cart_end_banner_init(struct OldCartEndBanner *banner)
{
    s32 i;

    for (i = 0; i < 9; i++)
    {
        banner->parts[i] = sprite_new(4, SPRITE_CART_BANNERS, 0, -1, -1, -1, -1);

        if (i > 3)
            banner->parts[i]->x = 40 + (i + 1) * 16;
        else
            banner->parts[i]->x = 40 + i * 16;

        banner->parts[i]->y = BANNER_Y;
        sprite_set_anim(banner->parts[i], OLD_ANIM_LEVEL_CLEAR + i, -1, NULL, 0);
        banner->shown[i] = 0;
        banner->delay[i] = i * BANNER_PART_DELAY;

        banner->phase[i] = 0;
    }

    banner->timer = 1000;
    return banner;
}

/* Returns 1 for the first 50 frames, then 0, and 2 when 200 of its 1000 frames are over. */
s32 old_cart_end_banner_update(struct OldCartEndBanner *banner)
{
    s32 i;
    s16 left;
    s16 turn;
    u16 width;

    left = --banner->timer;
    if (left < 800)
        return 2;
    if (left > 950)
        return 1;

    for (i = 0; i < 9; i++)
        TURN_BANNER_PART(banner, i);

    return 0;
}

struct OldCartFinalBanner *old_cart_final_banner_init(struct OldCartFinalBanner *banner)
{
    s32 i;

    for (i = 0; i < 5; i++)
    {
        banner->parts[i] = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);
        banner->parts[i]->x = 80 + i * 16;
        banner->parts[i]->y = BANNER_Y;
        sprite_set_anim(banner->parts[i], OLD_ANIM_CLEARED + i, -1, NULL, 0);
        sprite_turn_on(banner->parts[i]);
        banner->shown[i] = 0;
        banner->delay[i] = i * BANNER_PART_DELAY;

        banner->phase[i] = 0;
    }

    banner->state = SPIN_WAIT;
    banner->timer = 90;
    return banner;
}

/* Returns 1 when it has been shown long enough. */
s32 old_cart_final_banner_update(struct OldCartFinalBanner *banner)
{
    s32 i;
    s16 turn;
    u16 width;

    switch (banner->state)
    {
    case SPIN_WAIT:
        if (--banner->timer <= 0)
        {
            banner->timer = 200;
            banner->state++;
        }
        break;

    case SPIN_TURN:
        for (i = 0; i < 5; i++)
        {
            TURN_PART(banner, i)
        }

        if (--banner->timer <= 0)
            return 1;
        break;
    }

    return 0;
}
