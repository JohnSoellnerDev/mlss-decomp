/* The mine cart game: the banners at the end of a level and of the game. */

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
#define BANNER_ANIM_CLEARED      0x22
#define BANNER_ANIM_LEVEL_CLEAR  0x2E /* its second word is 6 further */
#define BANNER_ANIM_ENDLESS_OVER 0x39
#define BANNER_ANIM_GAME_OVER    0x4B

#define BANNER_HOLD_FRAMES 80
#define BANNER_Y           80

/* Shows a banner in the language of the game, `first` is the English one; `other` cannot happen. `shown` and
 * `made` are both the sprite. */
#define BANNER_SET_LANGUAGE(shown, made, first, other)    \
    switch (gSys.lang)                                    \
    {                                                     \
    case LANG_ENGLISH:                                    \
        sprite_set_anim(shown, (first), -1, NULL, 0);     \
        break;                                            \
    case LANG_FRENCH:                                     \
        sprite_set_anim(shown, (first) + 1, -1, NULL, 0); \
        break;                                            \
    case LANG_GERMAN:                                     \
        sprite_set_anim(shown, (first) + 2, -1, NULL, 0); \
        break;                                            \
    case LANG_ITALIAN:                                    \
        sprite_set_anim(shown, (first) + 3, -1, NULL, 0); \
        break;                                            \
    case LANG_SPANISH:                                    \
        sprite_set_anim(shown, (first) + 4, -1, NULL, 0); \
        break;                                            \
    default:                                              \
        sprite_set_anim(made, other, -1, NULL, 0);        \
        break;                                            \
    }

#define DROP_BANNER_PLACE_PART(part)                  \
    (part).sprite->x = ((part).x + (part).ofsX) >> 8; \
    (part).sprite->y = ((part).y + (part).ofsY) >> 8

/* A banner that waits above the middle of the screen */
#define DROP_BANNER_INIT(banner, first, other)                                                \
    banner->startX = PIXELS(SCREEN_WIDTH / 2);                                                \
    banner->floorY = PIXELS(BANNER_Y);                                                        \
    banner->unused = 0;                                                                       \
    banner->unused2 = 0;                                                                      \
    banner->timer = 300;                                                                      \
    banner->state = DROP_BANNER_FALL;                                                         \
                                                                                              \
    for (i = 0; i < DROP_BANNER_PARTS; i++)                                                   \
    {                                                                                         \
        sprite = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);                       \
        banner->parts[i].sprite = sprite;                                                     \
        BANNER_SET_LANGUAGE(banner->parts[i].sprite, sprite, i * 6 + (first), i * 6 + other); \
        sprite_turn_on(banner->parts[i].sprite);                                              \
        banner->parts[i].x = banner->startX;                                                  \
        banner->parts[i].y = -PIXELS(40);                                                     \
        banner->parts[i].ofsX = 0;                                                            \
        banner->parts[i].ofsY = 0;                                                            \
        banner->parts[i].speedX = 0;                                                          \
        banner->parts[i].speedY = 0;                                                          \
        DROP_BANNER_PLACE_PART(banner->parts[i]);                                             \
    }

/* It falls and bounces with 2/3 of its speed until a bounce is slower than a pixel a frame, then it rests.
 * Returns 1 when that is over. */
#define DROP_BANNER_STEP(banner)                                            \
    switch (banner->state)                                                  \
    {                                                                       \
    case DROP_BANNER_FALL:                                                  \
        for (i = 0; i < DROP_BANNER_PARTS; i++)                             \
        {                                                                   \
            banner->parts[i].speedY += 20;                                  \
            banner->parts[i].y += banner->parts[i].speedY;                  \
            if (banner->parts[i].y >= PIXELS(BANNER_Y))                     \
            {                                                               \
                banner->parts[i].speedY = -banner->parts[i].speedY * 2 / 3; \
                if (banner->parts[i].speedY >> 8 == 0)                      \
                {                                                           \
                    banner->timer = BANNER_HOLD_FRAMES;                     \
                    banner->state = DROP_BANNER_REST;                       \
                    return 0;                                               \
                }                                                           \
            }                                                               \
                                                                            \
            DROP_BANNER_PLACE_PART(banner->parts[i]);                       \
        }                                                                   \
        break;                                                              \
                                                                            \
    case DROP_BANNER_REST:                                                  \
        if (--banner->timer <= 0)                                           \
            return 1;                                                       \
        break;                                                              \
    }                                                                       \
                                                                            \
    return 0

/* The banner of a lost game in the endless level */
struct DropBanner *endless_over_banner_init(struct DropBanner *banner)
{
    struct Sprite *sprite;
    s32 i;

    DROP_BANNER_INIT(banner, BANNER_ANIM_ENDLESS_OVER, 62);
    return banner;
}

s32 endless_over_banner_step(struct DropBanner *banner)
{
    s32 i;

    DROP_BANNER_STEP(banner);
}

void endless_over_banner_destroy(struct DropBanner *banner, u32 flags)
{
    sprite_delete(banner->parts[0].sprite);
    if (flags & 1)
        heap_delete(banner);
}

/* Returns 1 when it has been shown long enough. */
s32 slide_banner_step(struct SlideBanner *banner)
{
    switch (banner->state)
    {
    case SLIDE_BANNER_NONE:
        break;

    case SLIDE_BANNER_MEET:
        if (--banner->timer < 0)
        {
            banner->timer = BANNER_HOLD_FRAMES;
            banner->state++;
        }

        banner->x[0] += 1000;
        banner->x[1] -= 1000;
        banner->sprites[0]->x = (banner->x[0] >> 8) + banner->xOfs[0];
        banner->sprites[1]->x = (banner->x[1] >> 8) + banner->xOfs[1];
        break;

    case SLIDE_BANNER_HOLD:
        if (--banner->timer > 0)
            return 0;
        return 1;
    }

    return 0;
}

void slide_banner_start(struct SlideBanner *banner)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        banner->sprites[i] = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);

        switch (gSys.lang)
        {
        case 0:
            sprite_set_anim(banner->sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR, -1, NULL, 0);
            break;

        case 1:
            sprite_set_anim(banner->sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR + 1, -1, NULL, 0);
            banner->xOfs[0] = -4;
            banner->xOfs[1] = 4;
            break;

        case 2:
            sprite_set_anim(banner->sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR + 2, -1, NULL, 0);
            banner->xOfs[0] = -4;
            banner->xOfs[1] = 4;
            break;

        case 3:
            sprite_set_anim(banner->sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR + 3, -1, NULL, 0);
            banner->xOfs[0] = -2;
            banner->xOfs[1] = 2;
            break;

        case 4:
            sprite_set_anim(banner->sprites[i], i * 6 + BANNER_ANIM_LEVEL_CLEAR + 4, -1, NULL, 0);
            banner->xOfs[0] = -2;
            banner->xOfs[1] = 2;
            break;

        default:
            sprite_set_anim(banner->sprites[i], i * 6 + 45, -1, NULL, 0);
            break;
        }

        sprite_turn_on(banner->sprites[i]);
        banner->x[i] = i * PIXELS(SCREEN_WIDTH);
        banner->sprites[i]->x = banner->x[i] >> 8;
        banner->sprites[i]->y = BANNER_Y;
    }

    banner->timer = 30;
    banner->state = SLIDE_BANNER_MEET;
}

void slide_banner_destroy(struct SlideBanner *banner, u32 flags)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        if (banner->sprites[i] != NULL)
            sprite_delete(banner->sprites[i]);
    }

    if (flags & 1)
        heap_delete(banner);
}

struct SlideBanner *slide_banner_init(struct SlideBanner *banner)
{
    s32 i;

    for (i = 0; i < 2; i++)
    {
        banner->sprites[i] = NULL;
        banner->x[i] = 0;
    }

    banner->timer = 0;
    banner->state = SLIDE_BANNER_NONE;
    banner->xOfs[0] = 0;
    banner->xOfs[1] = 0;

    return banner;
}

struct ZoomBanner *zoom_banner_init(struct ZoomBanner *banner)
{
    struct Sprite *sprite;

    sprite = sprite_new(4, SPRITE_CART_BANNERS, 1, -1, -1, -1, -1);
    banner->sprite = sprite;
    BANNER_SET_LANGUAGE(banner->sprite, sprite, BANNER_ANIM_CLEARED, 33);
    sprite_turn_on(banner->sprite);
    banner->sprite->x = SCREEN_WIDTH / 2;
    banner->sprite->y = BANNER_Y;
    banner->timer = 0;
    banner->angle = 256;

    banner->state = ZOOM_BANNER_GROW;
    return banner;
}

static inline void zoom_banner_set_scale(struct ZoomBanner *obj, s32 phase)
{
    obj->sprite->scaleX = SINE(phase) * 2;
    obj->sprite->scaleY = SINE(phase) * 2;
}

/* It grows past its full size and shrinks back a little. Returns 1 when it has been shown long enough. */
u32 zoom_banner_step(struct ZoomBanner *banner)
{
    s32 phase = banner->angle >> 8;

    switch (banner->state)
    {
    case ZOOM_BANNER_GROW:
        zoom_banner_set_scale(banner, phase);
        banner->angle += 512;
        if (phase > 64)
            banner->state++;
        break;

    case ZOOM_BANNER_SHRINK:
        zoom_banner_set_scale(banner, phase);
        banner->angle += FULL_TURN / 64;

        if (phase > 96)
        {
            banner->timer = BANNER_HOLD_FRAMES;
            banner->state++;
        }
        break;

    case ZOOM_BANNER_HOLD:
        if (--banner->timer > 0)
            return 0;
        return 1;
    }

    return 0;
}

void zoom_banner_destroy(struct ZoomBanner *banner, u32 flags)
{
    sprite_delete(banner->sprite);
    if (flags & 1)
        heap_delete(banner);
}

/* The banner of a lost game in the other levels */
struct DropBanner *game_over_banner_init(struct DropBanner *banner)
{
    struct Sprite *sprite;
    s32 i;

    DROP_BANNER_INIT(banner, BANNER_ANIM_GAME_OVER, 74);
    return banner;
}

s32 game_over_banner_step(struct DropBanner *banner)
{
    s32 i;

    DROP_BANNER_STEP(banner);
}

void game_over_banner_destroy(struct DropBanner *banner, u32 flags)
{
    sprite_delete(banner->parts[0].sprite);
    if (flags & 1)
        heap_delete(banner);
}
