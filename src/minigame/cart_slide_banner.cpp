/* The mine cart game: the banner that slides in at the end of a level. */

#include "global.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "minigame/cart_banners.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "system/heap.h"
#include "system/ram_routines.h"

#define BANNER_ANIM_LEVEL_CLEAR 0x2E /* its second word is 6 further */

/* Returns 1 when it has been shown long enough. */
s32 SlideBanner::step()
{
    switch (state)
    {
    case SLIDE_BANNER_NONE:
        break;

    case SLIDE_BANNER_MEET:
        if (--timer < 0)
        {
            timer = BANNER_HOLD_FRAMES;
            state++;
        }

        x[0] += 1000;
        x[1] -= 1000;
        sprites[0]->x = (x[0] >> 8) + xOfs[0];
        sprites[1]->x = (x[1] >> 8) + xOfs[1];
        break;

    case SLIDE_BANNER_HOLD:
        if (--timer > 0)
            return 0;

        return 1;
    }

    return 0;
}

/* Makes the two halves of the banner, each with its text for the game's language. */
void SlideBanner::start()
{
    for (s32 i = 0; i < 2; i++)
    {
        sprites[i] = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);

        /* the two halves are pushed apart by a different amount in each language */
        switch (gSys.lang)
        {
        case 0:
            sprite_set_anim(sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR, -1, NULL, 0);
            break;

        case 1:
            sprite_set_anim(sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR + 1, -1, NULL, 0);
            xOfs[0] = -4;
            xOfs[1] = 4;
            break;

        case 2:
            sprite_set_anim(sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR + 2, -1, NULL, 0);
            xOfs[0] = -4;
            xOfs[1] = 4;
            break;

        case 3:
            sprite_set_anim(sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR + 3, -1, NULL, 0);
            xOfs[0] = -2;
            xOfs[1] = 2;
            break;

        case 4:
            sprite_set_anim(sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR + 4, -1, NULL, 0);
            xOfs[0] = -2;
            xOfs[1] = 2;
            break;

        default:
            sprite_set_anim(sprites[i], i * 6 + 45, -1, NULL, 0);
            break;
        }

        sprite_turn_on(sprites[i]);

        /* the halves start apart: the first at the left, the second off the right edge */
        x[i] = i * (SCREEN_WIDTH * ONE_PIXEL);
        sprites[i]->x = x[i] >> 8;
        sprites[i]->y = BANNER_Y;
    }

    /* the halves slide together after a short wait */
    timer = 30;
    state = SLIDE_BANNER_MEET;
}

SlideBanner::SlideBanner()
{
    for (s32 i = 0; i < 2; i++)
    {
        sprites[i] = NULL;
        x[i] = 0;
    }

    timer = 0;
    state = SLIDE_BANNER_NONE;
    xOfs[0] = 0;
    xOfs[1] = 0;
}

SlideBanner::~SlideBanner()
{
    for (s32 i = 0; i < 2; i++)
    {
        if (sprites[i] != NULL)
            sprite_delete(sprites[i]);
    }
}
