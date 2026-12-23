#ifndef GUARD_MINIGAME_CART_BANNERS_H
#define GUARD_MINIGAME_CART_BANNERS_H

#include "global.h"

struct Sprite;

/* The banners at the end of a level of the mine cart game. Positions are 24.8. */

enum SlideBannerState
{
    SLIDE_BANNER_NONE,
    SLIDE_BANNER_MEET,
    SLIDE_BANNER_HOLD,
};

/* "LEVEL CLEAR": its two words slide together from the left and right edge of the screen. */
struct SlideBanner
{
    u16 timer;   /* frames left to slide or hold */
    s16 state;   /* enum SlideBannerState */
    u16 xOfs[2]; /* pixels that spread the longer words of some languages */
    struct Sprite *sprites[2];
    s32 x[2];
};

enum ZoomBannerState
{
    ZOOM_BANNER_GROW,
    ZOOM_BANNER_SHRINK,
    ZOOM_BANNER_HOLD,
};

/* The banner after the last level grows in the middle of the screen. */
struct ZoomBanner
{
    struct Sprite *sprite;
    s32 angle; /* 8.8 gSineTable index */
    s32 state; /* enum ZoomBannerState */
    s32 timer;
};

enum DropBannerState
{
    DROP_BANNER_FALL,
    DROP_BANNER_REST,
};

#define DROP_BANNER_PARTS 1

/* The banner of a lost game drops in from above the screen and bounces. */
struct DropBanner
{
    struct
    {
        struct Sprite *sprite;
        s32 x;
        s32 y;
        s32 speedX;
        s32 speedY;
        s32 ofsX; /* added on screen */
        s32 ofsY;
    } parts[DROP_BANNER_PARTS];

    s32 startX;
    s32 floorY;
    s32 unused;
    s32 unused2;
    s32 timer; /* frames to wait after the last bounce */
    s32 state; /* enum DropBannerState */
};

struct DropBanner *endless_over_banner_init(struct DropBanner *banner);
s32 endless_over_banner_step(struct DropBanner *banner);
void endless_over_banner_destroy(struct DropBanner *banner, u32 flags);
s32 slide_banner_step(struct SlideBanner *banner);
void slide_banner_start(struct SlideBanner *banner);
void slide_banner_destroy(struct SlideBanner *banner, u32 flags);
struct SlideBanner *slide_banner_init(struct SlideBanner *banner);
struct ZoomBanner *zoom_banner_init(struct ZoomBanner *banner);
u32 zoom_banner_step(struct ZoomBanner *banner);
void zoom_banner_destroy(struct ZoomBanner *banner, u32 flags);
struct DropBanner *game_over_banner_init(struct DropBanner *banner);
s32 game_over_banner_step(struct DropBanner *banner);
void game_over_banner_destroy(struct DropBanner *banner, u32 flags);

#endif /* GUARD_MINIGAME_CART_BANNERS_H */
