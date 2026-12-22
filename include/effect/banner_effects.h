#ifndef GUARD_EFFECT_BANNER_EFFECTS_H
#define GUARD_EFFECT_BANNER_EFFECTS_H

#include "global.h"

struct Sprite;

/* Text sprites that move in at the end of a level of the transition scenes (the code is in
 * effect_scene.c). Positions are 24.8 fixed point. */

/* Two sprites that start at the screen's left and right edges and slide together (cleared by
 * slide_banner_init, set up by slide_banner_start, moved by slide_banner_step). */
struct SlideBanner
{
    u16 timer;   /* frames left to slide or hold */
    s16 state;   /* 1: sliding, 2: holding */
    u16 xOfs[2]; /* per-language x nudge added to each sprite on screen, px */
    struct Sprite *sprites[2];
    s32 x[2];
};

/* A sprite that grows in along a sine wave (made by zoom_banner_init, stepped by
 * zoom_banner_step). */
struct ZoomBanner
{
    struct Sprite *sprite;
    s32 angle; /* 8.8 gSineTable index */
    s32 state;
    s32 timer;
};

/* A sprite that drops in from above the screen, bounces and rests (made by level6_game_over_banner_init and
 * game_over_banner_init, moved by level6_game_over_banner_step and game_over_banner_step). */
struct DropBanner
{
    struct
    {
        struct Sprite *sprite;
        s32 x;
        s32 y;
        s32 unkC;
        s32 speedY;
        s32 ofsX; /* added on screen */
        s32 ofsY;
    } parts[1];

    s32 startX;
    s32 floorY;
    s32 unk24;
    s32 unk28;
    s32 timer; /* frames to wait after the last bounce */
    s32 state; /* 0: falling, 1: waiting */
};

struct DropBanner *level6_game_over_banner_init(struct DropBanner *banner);
s32 level6_game_over_banner_step(struct DropBanner *banner);
void level6_game_over_banner_destroy(struct DropBanner *banner, u32 flags);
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

#endif // GUARD_EFFECT_BANNER_EFFECTS_H
