/* Small helpers for the screens: interrupts off, random numbers, scroll positions, fade to the next part */

#include "mario_bros/screen_util.h"
#include "mario_bros/main.h"

void mb_stop_irqs(void)
{
    REG_DISPSTAT = 0;
    REG_IE = 0;
    REG_IME = 0;
}

void mb_screen_off(void)
{
    REG_DISPCNT = DISPCNT_FORCED_BLANK;
    REG_IE = 0;
    REG_DISPSTAT = 0;
}

/* Two steps of the random numbers in random[1] (times 5 plus 1) and random[2] (a shift register). */
void mb_rand_step(void)
{
    u8 i;

    for (i = 0; i < 2; i++)
    {
        s32 old;
        s32 bits;

        gMb.random[1] = gMb.random[1] + (gMb.random[1] << 2) + 1;
        old = gMb.random[2];
        bits = old << 1;
        gMb.random[2] = bits;

        if (!(old & 0x80))
        {
            if (!(bits & 0x20))
                gMb.random[2] = bits + 1;
        }
        else
        {
            if (bits & 0x20)
                gMb.random[2] = bits + 1;
        }
    }
}

void mb_reset_scroll(void)
{
    gMb.scroll[0].x = 0;
    gMb.scroll[1].x = 0;
    gMb.scroll[2].x = 0;
    gMb.scroll[3].x = 0;
    gMb.scroll[0].y = 0;
    gMb.scroll[1].y = 0;
    gMb.scroll[2].y = 0;
    gMb.scroll[3].y = 0;
}

/* One step of the fade; at its end the program goes on with stage. */
void mb_fade_to_stage(u8 stage)
{
    gMb.bldy++;

    if (gMb.bldy & 0x20)
    {
        gMb.bldy = 31;
        gMb.stage = stage;
        gMb.phase = 0;
    }
}
