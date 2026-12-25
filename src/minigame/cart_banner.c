/* The mine cart game: the counter of the diamonds and the title of a level. */

#include "global.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "minigame/cart_banner.h"
#include "minigame/cart_classes.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "system/sound.h"

/* Makes the counter, at 0, in the upper right corner of the screen. */
struct CartCounter *cart_counter_init(struct CartCounter *counter)
{
    s32 i;
    struct Sprite **digit;

    counter->value = 0;
    counter->digits[2] = NULL;
    counter->digits[1] = NULL;
    counter->digits[0] = NULL;
    counter->effect = COUNTER_EFFECT_NONE;
    counter->effectTimer = 0;
    counter->shake = 0;
    counter->framesShown = 0;

    counter->x = PIXELS(232);
    counter->y = PIXELS(20);

    counter->firstRecord = 0;
    counter->blinkTimer = 0;

    for (i = 0; i < 3; i++)
    {
        digit = &counter->digits[i];
        *digit = sprite_new(4, SPRITE_CART_DIGITS, 0, -1, -1, -1, -1);
        sprite_set_anim(*digit, COUNTER_DIGITS_BLINK, -1, NULL, 0);
        sprite_turn_on(*digit);
        (*digit)->x = 216 + i * 8;
        (*digit)->y = 16;
    }

    cart_counter_show(counter);
    return counter;
}

/* One frame of the counter: shakes it, or switches its colour every six frames. */
void cart_counter_update(struct CartCounter *counter)
{
    s32 i;

    switch (counter->effect)
    {
    case COUNTER_EFFECT_NONE:
        break;

    case COUNTER_EFFECT_SHAKE:
        counter->effectTimer -= 1;
        if (counter->effectTimer <= 0)
        {
            counter->effect = COUNTER_EFFECT_NONE;
        }
        else
        {
            counter->shake = 4 - counter->shake;
            for (i = 0; i < 3; i++)
                counter->digits[i]->x += counter->shake - 2;
        }
        break;

    case COUNTER_EFFECT_BLINK:
        counter->effectTimer -= 1;
        if (counter->effectTimer <= 0)
        {
            counter->blinkTimer = 0;
            counter->firstRecord = 0;
            counter->effect = COUNTER_EFFECT_NONE;
            cart_counter_show(counter);
        }
        else
        {
            counter->blinkTimer -= 1;
            if (counter->blinkTimer < 0)
            {
                counter->firstRecord = COUNTER_DIGITS_BLINK - counter->firstRecord;
                counter->blinkTimer = 5;
                cart_counter_show(counter);
            }

            counter->framesShown += 1;
        }
        break;
    }
}

/* One frame of the title of a level: it slides in, holds for a second and leaves to the right. */
u32 cart_title_update(struct CartTitle *title)
{
    switch (title->state)
    {
    case TITLE_NONE:
        return TITLE_BUSY;

    case TITLE_SLIDE_IN:
        title->speed -= title->accel;
        title->x += title->speed;
        title->sprite->x = title->x >> 8;

        if (title->speed >= 0)
            return TITLE_BUSY;

        title->timer = 0;
        title->state++;
        /* fall through */

    case TITLE_HOLD:
        title->timer++;
        if (title->timer >= 60)
        {
            play_sound(SOUND_CART_START, -1);
            title->timer = 0;
            title->state++;
            return TITLE_LEAVES;
        }

        return TITLE_BUSY;

    case TITLE_SLIDE_OUT:
        title->speed += title->accel;
        title->x += title->speed;
        title->sprite->x = title->x >> 8;
        if (title->x < PIXELS(SCREEN_WIDTH))
            return TITLE_BUSY;

        sprite_delete(title->sprite);
        title->sprite = NULL;
        return TITLE_GONE;
    }

    return TITLE_BUSY;
}

/* Shows the title in the game's language. */
void cart_title_start(struct CartTitle *title)
{
    title->sprite = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);

    switch (gSys.lang)
    {
    case LANG_ENGLISH:
        sprite_set_anim(title->sprite, 28, -1, NULL, 0);
        break;
    case LANG_FRENCH:
        sprite_set_anim(title->sprite, 29, -1, NULL, 0);
        break;
    case LANG_GERMAN:
        sprite_set_anim(title->sprite, 30, -1, NULL, 0);
        break;
    case LANG_ITALIAN:
        sprite_set_anim(title->sprite, 31, -1, NULL, 0);
        break;
    case LANG_SPANISH:
        sprite_set_anim(title->sprite, 32, -1, NULL, 0);
        break;
    default:
        sprite_set_anim(title->sprite, 27, -1, NULL, 0);
        break;
    }

    sprite_turn_on(title->sprite);
    title->sprite->x = title->x >> 8;
    title->sprite->y = title->y >> 8;
    title->state = TITLE_SLIDE_IN;
}
