#ifndef GUARD_EFFECT_BANNER_EFFECTS_H
#define GUARD_EFFECT_BANNER_EFFECTS_H

#include "global.h"

struct Sprite;

/* Text sprites that move in at the end of a level of the transition scenes (the code is in
 * effect_scene.c). Positions are 24.8 fixed point. */

/* Two sprites that start at the screen's left and right edges and slide together (cleared by
 * obj_clear_bounds, set up by effect_init_sprite_pair, moved by effect_step_b). */
struct SpritePair
{
    u16 timer;   /* frames left to slide or hold */
    s16 state;   /* 1: sliding, 2: holding */
    u16 xOfs[2]; /* per-language x nudge added to each sprite on screen, px */
    struct Sprite *sprites[2];
    s32 x[2];
};

/* A sprite that grows in along a sine wave (made by effect_create_sprites, stepped by
 * effect_step_c). */
struct ZoomBanner
{
    struct Sprite *sprite;
    s32 angle; /* 8.8 gSineTable index */
    s32 state;
    s32 timer;
};

/* A sprite that drops in from above the screen, bounces and rests (made by effect_init_sprites and
 * effect_init_sprites_b, moved by effect_step_a and effect_step_d). */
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

struct DropBanner *effect_init_sprites(struct DropBanner *banner);
s32 effect_step_a(struct DropBanner *banner);
void obj_release_child_free(struct DropBanner *banner, u32 flags);
s32 effect_step_b(struct SpritePair *pair);
void effect_init_sprite_pair(struct SpritePair *pair);
void obj_release_two_children(struct SpritePair *pair, u32 flags);
struct SpritePair *obj_clear_bounds(struct SpritePair *pair);
struct ZoomBanner *effect_create_sprites(struct ZoomBanner *banner);
u32 effect_step_c(struct ZoomBanner *banner);
void obj_release_child_free_b(struct ZoomBanner *banner, u32 flags);
struct DropBanner *effect_init_sprites_b(struct DropBanner *banner);
s32 effect_step_d(struct DropBanner *banner);
void obj_release_child_free_c(struct DropBanner *banner, u32 flags);

#endif // GUARD_EFFECT_BANNER_EFFECTS_H
