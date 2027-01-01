/* The mine cart game: the banner that grows at the end of a level. */

#include "global.h"
#include "gfx/sprite.h"
#include "gfx/sprite_alloc.h"
#include "minigame/cart_banners.h"
#include "struct/cart_obj.h"
#include "struct/sprite.h"
#include "struct/sys.h"
#include "system/heap.h"
#include "system/ram_routines.h"

/* The first animation of SPRITE_CART_BANNERS for each banner; one more for each language */
#define BANNER_ANIM_CLEARED 0x22

/* Makes the banner that grows in the middle of the screen, with its text for the game's language. */
ZoomBanner::ZoomBanner()
{
    sprite = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);

    /* each language has its own picture of the text */
    switch (gSys.lang)
    {
    case LANG_ENGLISH:
        sprite_set_anim(sprite, BANNER_ANIM_CLEARED, -1, NULL, 0);
        break;
    case LANG_FRENCH:
        sprite_set_anim(sprite, BANNER_ANIM_CLEARED + 1, -1, NULL, 0);
        break;
    case LANG_GERMAN:
        sprite_set_anim(sprite, BANNER_ANIM_CLEARED + 2, -1, NULL, 0);
        break;
    case LANG_ITALIAN:
        sprite_set_anim(sprite, BANNER_ANIM_CLEARED + 3, -1, NULL, 0);
        break;
    case LANG_SPANISH:
        sprite_set_anim(sprite, BANNER_ANIM_CLEARED + 4, -1, NULL, 0);
        break;
    default:
        sprite_set_anim(sprite, 33, -1, NULL, 0);
        break;
    }

    /* the banner is shown in the middle of the screen; then it grows */
    sprite_turn_on(sprite);
    sprite->x = SCREEN_WIDTH / 2;
    sprite->y = BANNER_Y;
    timer = 0;
    angle = 256;
    state = ZOOM_BANNER_GROW;
}

/* It grows past its full size and shrinks back a little. Returns 1 when it has been shown long enough. */
u32 ZoomBanner::step()
{
    /* the size follows a sine wave: the phase is the high byte of the angle */
    s32 phase = angle >> 8;

    switch (state)
    {
    case ZOOM_BANNER_GROW:
        sprite->scaleX = gSineTable[phase & 0xFF] / 64 * 2;
        sprite->scaleY = gSineTable[phase & 0xFF] / 64 * 2;
        angle += 512;
        if (phase > 64)
            state++;

        break;

    case ZOOM_BANNER_SHRINK:
        sprite->scaleX = gSineTable[phase & 0xFF] / 64 * 2;
        sprite->scaleY = gSineTable[phase & 0xFF] / 64 * 2;
        angle += FULL_TURN / 64;

        /* the shrink is over: the banner is held on the screen for a while */
        if (phase > 96)
        {
            timer = BANNER_HOLD_FRAMES;
            state++;
        }

        break;

    case ZOOM_BANNER_HOLD:
        /* the banner is held until its timer runs out */
        if (--timer > 0)
            return 0;

        return 1;
    }

    return 0;
}

ZoomBanner::~ZoomBanner()
{
    sprite_delete(sprite);
}
