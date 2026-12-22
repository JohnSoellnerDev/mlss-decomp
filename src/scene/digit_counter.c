/* Three-digit counter sprites that shake or count down. */

#include "global.h"
#include "struct/sprite.h"
#include "gfx/sprite_parts.h"
#include "scene/obj_blocks.h"
#include "scene/digit_counter.h"
#include "scene/transition_states.h"

/* Sets up a three-digit counter at 0: clears its state and creates one sprite per digit, 8 pixels
 * apart from (0xD8, 0x10), then shows the value. */
struct DigitCounter *obj_create_digits(struct DigitCounter *counter)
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
    counter->unk2C = 0;
    counter->unk14 = 0xE800;
    counter->unk18 = 0x1400;
    counter->firstRecord = 0;
    counter->blinkTimer = 0;

    for (i = 0; i < 3; i++)
    {
        digit = &counter->digits[i];
        *digit = create_obj_de4(4, 0x500C, 0, -1, -1, -1, -1);
        obj_load_record(*digit, 0xA, -1, NULL, 0);
        sprite_update_cd0(*digit);
        (*digit)->x = 0xD8 + i * 8;
        (*digit)->y = 0x10;
    }

    obj_update_digits(counter);
    return counter;
}

/*
 * Runs one frame of a digit counter. While shaking (state 1), the three digit sprites move by 2 pixels
 * back and forth, for the frames left in unk24; then it's idle. While blinking (state 2), the first
 * digit record flips colour every 6 frames, and the counter returns to idle when its time runs out.
 */
void obj_shake_or_countdown(struct DigitCounter *counter)
{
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
            {
                s32 x = (u16)counter->digits[0]->x - 2;
                counter->digits[0]->x = counter->shake + x;
            }
            {
                s32 x = (u16)counter->digits[1]->x - 2;
                counter->digits[1]->x = counter->shake + x;
            }
            {
                s32 x = (u16)counter->digits[2]->x - 2;
                counter->digits[2]->x = counter->shake + x;
            }
        }
        break;
    case COUNTER_EFFECT_BLINK:
        counter->effectTimer -= 1;
        if (counter->effectTimer <= 0)
        {
            counter->blinkTimer = 0;
            counter->firstRecord = 0;
            counter->effect = COUNTER_EFFECT_NONE;
            obj_update_digits(counter);
        }
        else
        {
            counter->blinkTimer -= 1;
            if (counter->blinkTimer < 0)
            {
                counter->firstRecord = 0xA - counter->firstRecord;
                counter->blinkTimer = 5;
                obj_update_digits(counter);
            }
            counter->unk2C += 1;
        }
        break;
    }
}
