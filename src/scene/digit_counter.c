/* The diamond counter of the mine cart game. */

#include "global.h"
#include "struct/sprite.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/digit_counter.h"
#include "scene/transition_states.h"
#include "struct/cart_obj.h"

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
    counter->x = 0xE800;
    counter->y = 0x1400;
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
