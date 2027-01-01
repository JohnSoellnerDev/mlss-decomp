/* The mine cart game: the banner of the Game Over. */

#include "global.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "minigame/cart_banners.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "system/heap.h"
#include "system/ram_routines.h"

#define BANNER_ANIM_GAME_OVER 0x4B

/* The banner of a lost game in the other levels */
GameOverBanner::GameOverBanner()
{
    startX = SCREEN_WIDTH / 2 * ONE_PIXEL;
    floorY = BANNER_Y * ONE_PIXEL;
    unused = 0;
    unused2 = 0;
    timer = 300;
    state = DROP_BANNER_FALL;

    /* the banner is built from parts, one sprite for each part */
    for (s32 i = 0; i < DROP_BANNER_PARTS; i++)
    {
        parts[i].sprite = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);

        /* the picture of each part depends on the language */
        switch (gSys.lang)
        {
        case LANG_ENGLISH:
            sprite_set_anim(parts[i].sprite, i * 6 + BANNER_ANIM_GAME_OVER, -1, NULL, 0);
            break;
        case LANG_FRENCH:
            sprite_set_anim(parts[i].sprite, i * 6 + BANNER_ANIM_GAME_OVER + 1, -1, NULL, 0);
            break;
        case LANG_GERMAN:
            sprite_set_anim(parts[i].sprite, i * 6 + BANNER_ANIM_GAME_OVER + 2, -1, NULL, 0);
            break;
        case LANG_ITALIAN:
            sprite_set_anim(parts[i].sprite, i * 6 + BANNER_ANIM_GAME_OVER + 3, -1, NULL, 0);
            break;
        case LANG_SPANISH:
            sprite_set_anim(parts[i].sprite, i * 6 + BANNER_ANIM_GAME_OVER + 4, -1, NULL, 0);
            break;
        default:
            sprite_set_anim(parts[i].sprite, i * 6 + 74, -1, NULL, 0);
            break;
        }

        /* the part is shown, and starts 40 pixels above the screen, in the middle */
        sprite_turn_on(parts[i].sprite);
        parts[i].x = startX;
        parts[i].y = -40 * ONE_PIXEL;
        parts[i].ofsX = 0;
        parts[i].ofsY = 0;
        parts[i].speedX = 0;
        parts[i].speedY = 0;
        parts[i].sprite->x = (parts[i].x + parts[i].ofsX) >> 8;
        parts[i].sprite->y = (parts[i].y + parts[i].ofsY) >> 8;
    }
}

/* The game over banner falls, bounces with two thirds of its speed each time, and rests for a while. It
 * returns 1 when that is over. */
s32 GameOverBanner::step()
{
    /* It falls and bounces with 2/3 of its speed until a bounce is slower than a pixel a frame, then it
     * rests. Returns 1 when that is over. */
    switch (state)
    {
    case DROP_BANNER_FALL:
        /* each part of the banner falls on its own */
        for (s32 i = 0; i < DROP_BANNER_PARTS; i++)
        {
            parts[i].speedY += 20;
            parts[i].y += parts[i].speedY;

            /* a part reaches its resting height: it bounces up with two thirds of its speed */
            if (parts[i].y >= BANNER_Y * ONE_PIXEL)
            {
                parts[i].speedY = -parts[i].speedY * 2 / 3;

                /* the bounce is less than a pixel: the banner rests */
                if (parts[i].speedY >> 8 == 0)
                {
                    timer = BANNER_HOLD_FRAMES;
                    state = DROP_BANNER_REST;
                    return 0;
                }
            }

            /* the sprite follows the part */
            parts[i].sprite->x = (parts[i].x + parts[i].ofsX) >> 8;
            parts[i].sprite->y = (parts[i].y + parts[i].ofsY) >> 8;
        }

        break;

    /* the banner stays for a while, then the step is over */
    case DROP_BANNER_REST:
        if (--timer <= 0)
            return 1;

        break;
    }

    return 0;
}

GameOverBanner::~GameOverBanner()
{
    sprite_delete(parts[0].sprite);
}
