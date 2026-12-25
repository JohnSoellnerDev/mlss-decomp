/* Effects 1 to 39: the stars and puffs of the heroes' attacks and jumps, and the functions that start
 * them. */

#include "global.h"
#include "effect/battle_effects.h"
#include "effect/fx_heroes.h"
#include "effect/point_model.h"
#include "effect/point_model_steps.h"
#include "struct/point_model.h"
#include "struct/sprite.h"

/* point_draw for an effect with a word of state that it does not use. */
static inline void point_draw_stateless(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 unused = *data++;

    MODEL_DRAW_ONE(obj, obj->sprite, data);
    data = obj->data;
    *data = unused;
}

extern const u32 gFxPuffPairTinyStart[];
extern const u32 gFxPuffPairSmallStart[];
extern const u32 gFxPuffPairMediumStart[];
extern const u32 gFxPuffPairLargeStart[];
extern const u32 gFxStarTossShrinkStart[];
extern const u32 gFxStarTossShrinkFlipStart[];

extern const u32 gFxStarCircle4SpreadStart[];
extern const u32 gFxStarPairSpreadStart[];
extern const u32 gFxFlameWispStart[];
extern const u32 gFxStarForkStart[];
extern const u32 gFxStarForkFlipStart[];
extern const u32 gFxIceDropsStart[];
extern const u32 gFxPuffRing5SpreadStart[];

extern const u32 gFxStarHoop5Spin100Start[];
extern const u32 gFxStarHoop5Spin150Start[];
extern const u32 gFxStarHoop6Spin200Start[];
extern const u32 gFxStarSlide100Start[];
extern const u32 gFxStarSlide100FlipStart[];
extern const u32 gFxStarSlide150Start[];
extern const u32 gFxStarSlide150FlipStart[];
extern const u32 gFxStarSlide200Start[];
extern const u32 gFxStarSlide200FlipStart[];

extern const u32 gFxStarRiseShrinkStart[];
extern const u32 gFxPuffRing4Spin125Start[];
extern const u32 gFxPuffRing6SpinStart[];
extern const u32 gFxPuffShrink100Start[];
extern const u32 gFxPuffShrink125Start[];
extern const u32 gFxPuffShrink150Start[];
extern const u32 gFxPuffShrink175Start[];

extern const u32 gFxStarRing5Spin100Start[];
extern const u32 gFxStarRing5Spin175Start[];
extern const u32 gFxStarRing5Spin200Start[];
extern const u32 gFxPuffRing5Spin125Start[];
extern const u32 gFxPuffRing4Spin150Start[];
extern const u32 gFxPuffRing5Spin175Start[];
extern const u32 gFxPuffRing5TurnSmallStart[];
extern const u32 gFxPuffRing5TurnLargeStart[];
extern const u32 gFxPuffRing6TurnStart[];

/* A ring that turns slowly as it spreads. */
#define MODEL_SPREAD_TURNING(obj, count)            \
    {                                               \
        u32 *data = obj->data;                      \
        s32 zoom = *data++;                         \
        s32 zoomSpeed = *data++;                    \
        s32 spin = *data++;                         \
                                                    \
        MODEL_DRAW(obj, obj->sprite, data, count, { \
            MODEL_SCALE(x, y, z, zoom);             \
            MODEL_ROTATE(z, x, spin);               \
            MODEL_ROTATE(y, z, 32);                 \
            y -= PIXELS(8);                         \
        });                                         \
        zoom += zoomSpeed;                          \
        zoomSpeed = (zoomSpeed * 3) / 4;            \
        spin += 2;                                  \
        data = obj->data;                           \
        *data++ = zoom;                             \
        *data++ = zoomSpeed;                        \
        *data = spin;                               \
    }

void fx_puff_pair_tiny(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 0, FIXED(4), 4);
}

void fx_puff_pair_small(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 0, FIXED(4), 4);
}

void fx_puff_pair_medium(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 0, FIXED(4), 4);
}

void fx_puff_pair_large(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 0, FIXED(4), 5);
}

void fx_star_toss_shrink(struct PointModel *obj)
{
    STAR_TWINS_SHRINK(obj, FIXED(1.5));
}

void fx_star_toss_shrink_flip(struct PointModel *obj)
{
    STAR_TWINS_SHRINK(obj, FIXED(1.5));
}

void fx_star_circle4_spread(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 age = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW(obj, sprite, data, 4, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);
    });

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;
    age++;
    MODEL_SIZE_SPRITE(sprite, FIXED(1.5) - age);

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = age;
}

void fx_star_pair_spread(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 2, 0, 0, 4);
}

void fx_flame_wisp(struct PointModel *obj)
{
    point_draw_stateless(obj);
}

void fx_star_fork(struct PointModel *obj)
{
    point_draw_stateless(obj);
}

void fx_star_fork_flip(struct PointModel *obj)
{
    point_draw_stateless(obj);
}

void fx_ice_drops(struct PointModel *obj)
{
    point_draw_stateless(obj);
}

void fx_puff_ring5_spread(struct PointModel *obj)
{
    MODEL_SPREAD_EASE(obj, 5, 42, FIXED(4), 4);
}

void fx_star_hoop5_spin_100(struct PointModel *obj)
{
    MODEL_SPIN_HOOP(obj, 5, 5, FIXED(1));
}

void fx_star_hoop5_spin_150(struct PointModel *obj)
{
    MODEL_SPIN_HOOP(obj, 5, 5, FIXED(1.5));
}

void fx_star_hoop6_spin_200(struct PointModel *obj)
{
    MODEL_SPIN_HOOP(obj, 6, 6, FIXED(2));
}

void fx_star_slide_100(struct PointModel *obj)
{
    POINT_SHRINK(obj, FIXED(1));
}

void fx_star_slide_100_flip(struct PointModel *obj)
{
    POINT_SHRINK(obj, FIXED(1));
}

void fx_star_slide_150(struct PointModel *obj)
{
    POINT_SHRINK(obj, FIXED(1.5));
}

void fx_star_slide_150_flip(struct PointModel *obj)
{
    POINT_SHRINK(obj, FIXED(1.5));
}

void fx_star_slide_200(struct PointModel *obj)
{
    POINT_SHRINK(obj, FIXED(2));
}

void fx_star_slide_200_flip(struct PointModel *obj)
{
    POINT_SHRINK(obj, FIXED(2));
}

void fx_star_rise(struct PointModel *obj)
{
    point_draw(obj);
}

void fx_star_rise_shrink(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 age = *data++;
    struct Sprite *sprite = obj->sprite;

    MODEL_DRAW_ONE(obj, sprite, data);
    age++;
    sprite->scaleX = FIXED(1.5) - age;
    sprite->scaleY = FIXED(1) - age;
    data = obj->data;
    *data = age;
}

void fx_puff_ring4_spin_125(struct PointModel *obj)
{
    MODEL_SPIN_RING(obj, 4, 48, 4, FIXED(1.25));
}

void fx_puff_ring6_spin(struct PointModel *obj)
{
    u32 *data = obj->data;
    s32 zoom = *data++;
    s32 zoomSpeed = *data++;
    s32 spin = *data++;

    MODEL_DRAW(obj, obj->sprite, data, 6, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
    });

    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 3) / 4;
    spin += 3;

    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = spin;
}

void fx_puff_shrink_100(struct PointModel *obj)
{
    POINT_SHRINK(obj, FIXED(1));
}

void fx_puff_shrink_125(struct PointModel *obj)
{
    POINT_SHRINK(obj, FIXED(1.25));
}

void fx_puff_shrink_150(struct PointModel *obj)
{
    POINT_SHRINK(obj, FIXED(1.5));
}

void fx_puff_shrink_175(struct PointModel *obj)
{
    POINT_SHRINK(obj, FIXED(1.75));
}

void fx_star_ring5_spin_100(struct PointModel *obj)
{
    MODEL_SPIN_RING(obj, 5, 36, 4, FIXED(1));
}

void fx_star_ring5_spin_175(struct PointModel *obj)
{
    MODEL_SPIN_RING(obj, 5, 36, 4, FIXED(1.75));
}

void fx_star_ring5_spin_200(struct PointModel *obj)
{
    MODEL_SPIN_RING(obj, 5, 36, 5, FIXED(2));
}

void fx_puff_ring5_spin_125(struct PointModel *obj)
{
    MODEL_SPIN_RING(obj, 5, 32, 2, FIXED(1.25));
}

void fx_puff_ring4_spin_150(struct PointModel *obj)
{
    MODEL_SPIN_RING(obj, 4, 32, 4, FIXED(1.5));
}

void fx_puff_ring5_spin_175(struct PointModel *obj)
{
    MODEL_SPIN_RING(obj, 5, 32, 4, FIXED(1.75));
}

void fx_puff_ring5_turn_small(struct PointModel *obj)
{
    MODEL_SPREAD_TURNING(obj, 5);
}

void fx_puff_ring5_turn_large(struct PointModel *obj)
{
    MODEL_SPREAD_TURNING(obj, 5);
}

void fx_puff_ring6_turn(struct PointModel *obj)
{
    MODEL_SPREAD_TURNING(obj, 6);
}

void spawn_fx_puff_ring6_turn(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring6_turn, FX_SPRITE_PUFF, 3, 0, 6, mirrored, mirrored,
                      gFxPuffRing6TurnStart, 3);
}

void spawn_fx_puff_ring5_turn_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring5_turn_large, FX_SPRITE_PUFF, 2, 0, 5, mirrored, mirrored,
                      gFxPuffRing5TurnLargeStart, 3);
}

void spawn_fx_puff_ring5_turn_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring5_turn_small, FX_SPRITE_PUFF, 1, 0, 5, mirrored, mirrored,
                      gFxPuffRing5TurnSmallStart, 3);
}

void spawn_fx_puff_ring5_spin_175(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring5_spin_175, FX_SPRITE_PUFF, 1, 0, 5, mirrored, mirrored,
                      gFxPuffRing5Spin175Start, 5);
}

void spawn_fx_puff_ring4_spin_150(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring4_spin_150, FX_SPRITE_PUFF, 1, 0, 4, mirrored, mirrored,
                      gFxPuffRing4Spin150Start, 5);
}

void spawn_fx_puff_ring5_spin_125(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring5_spin_125, FX_SPRITE_PUFF, 1, 0, 5, mirrored, mirrored,
                      gFxPuffRing5Spin125Start, 5);
}

void spawn_fx_star_ring5_spin_200(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_ring5_spin_200, FX_SPRITE_STAR, 7, 0, 5, mirrored, mirrored,
                      gFxStarRing5Spin200Start, 5);
}

void spawn_fx_star_ring5_spin_175(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_ring5_spin_175, FX_SPRITE_STAR, 7, 0, 5, mirrored, mirrored,
                      gFxStarRing5Spin175Start, 5);
}

void spawn_fx_star_ring5_spin_100(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_ring5_spin_100, FX_SPRITE_STAR, 2, 0, 5, mirrored, mirrored,
                      gFxStarRing5Spin100Start, 5);
}

void spawn_fx_puff_shrink_175(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_shrink_175, FX_SPRITE_PUFF, 0, 0, 1, mirrored, mirrored,
                      gFxPuffShrink175Start, 1);
}

void spawn_fx_puff_shrink_150(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_shrink_150, FX_SPRITE_PUFF, 0, 0, 1, mirrored, mirrored,
                      gFxPuffShrink150Start, 1);
}

void spawn_fx_puff_shrink_125(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_shrink_125, FX_SPRITE_PUFF, 0, 0, 1, mirrored, mirrored,
                      gFxPuffShrink125Start, 1);
}

void spawn_fx_puff_shrink_100(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_shrink_100, FX_SPRITE_PUFF, 0, 0, 1, mirrored, mirrored,
                      gFxPuffShrink100Start, 1);
}

void spawn_fx_puff_ring6_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring6_spin, FX_SPRITE_PUFF, 5, 0, 6, mirrored, mirrored,
                      gFxPuffRing6SpinStart, 3);
}

void spawn_fx_puff_ring4_spin_125(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring4_spin_125, FX_SPRITE_PUFF, 2, 0, 4, mirrored, mirrored,
                      gFxPuffRing4Spin125Start, 5);
}

void spawn_fx_star_rise_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_rise_shrink, FX_SPRITE_STAR, 9, 0, 1, mirrored, mirrored,
                      gFxStarRiseShrinkStart, 1);
}

void spawn_fx_star_rise(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_rise, FX_SPRITE_STAR_RISE, 9, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_fx_star_slide_200_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_slide_200_flip, FX_SPRITE_STAR_SMEAR, 1, 0, 1, mirrored, mirrored,
                      gFxStarSlide200FlipStart, 1);
}

void spawn_fx_star_slide_200(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_slide_200, FX_SPRITE_STAR_LARGE, 1, 0, 1, mirrored, 0,
                      gFxStarSlide200Start, 1);
}

void spawn_fx_star_slide_150_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_slide_150_flip, FX_SPRITE_STAR_SMEAR, 1, 0, 1, mirrored, mirrored,
                      gFxStarSlide150FlipStart, 1);
}

void spawn_fx_star_slide_150(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_slide_150, FX_SPRITE_STAR_SMEAR, 1, 0, 1, mirrored, 0,
                      gFxStarSlide150Start, 1);
}

void spawn_fx_star_slide_100_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_slide_100_flip, FX_SPRITE_STAR_SMEAR, 1, 0, 1, mirrored, mirrored,
                      gFxStarSlide100FlipStart, 1);
}

void spawn_fx_star_slide_100(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_slide_100, FX_SPRITE_STAR_SMEAR, 1, 0, 1, mirrored, 0,
                      gFxStarSlide100Start, 1);
}

void spawn_fx_star_hoop6_spin_200(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 29, fx_star_hoop6_spin_200, FX_SPRITE_STAR, 7, 0, 6, mirrored, mirrored,
                      gFxStarHoop6Spin200Start, 5);
}

void spawn_fx_star_hoop5_spin_150(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 31, fx_star_hoop5_spin_150, FX_SPRITE_STAR, 7, 0, 5, mirrored, mirrored,
                      gFxStarHoop5Spin150Start, 5);
}

void spawn_fx_star_hoop5_spin_100(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 25, fx_star_hoop5_spin_100, FX_SPRITE_STAR, 7, 0, 5, mirrored, mirrored,
                      gFxStarHoop5Spin100Start, 5);
}

void spawn_fx_puff_ring5_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_ring5_spread, FX_SPRITE_PUFF, 2, 0, 5, mirrored, mirrored,
                      gFxPuffRing5SpreadStart, 2);
}

void spawn_fx_ice_drops(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_ice_drops, FX_SPRITE_ICE, 1, 0, 1, mirrored, mirrored, gFxIceDropsStart,
                      1);
}

void spawn_fx_star_fork_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_fork_flip, FX_SPRITE_STAR_SMEAR, 2, 0, 1, mirrored, mirrored,
                      gFxStarForkFlipStart, 1);
}

void spawn_fx_star_fork(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_fork, FX_SPRITE_STAR_SMEAR, 2, 0, 1, mirrored, 0, gFxStarForkStart,
                      1);
}

void spawn_fx_flame_wisp(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_flame_wisp, FX_SPRITE_FLAME_WISP, 0, 0, 1, mirrored, mirrored,
                      gFxFlameWispStart, 1);
}

void spawn_fx_star_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_pair_spread, FX_SPRITE_STAR_RISE, 12, 0, 2, mirrored, mirrored,
                      gFxStarPairSpreadStart, 2);
}

void spawn_fx_star_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_circle4_spread, FX_SPRITE_STAR, 10, 0, 4, mirrored, mirrored,
                      gFxStarCircle4SpreadStart, 3);
}

void spawn_fx_star_toss_shrink_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_toss_shrink_flip, FX_SPRITE_STAR, 0, 0, 1, mirrored, mirrored,
                      gFxStarTossShrinkFlipStart, 2);
}

void spawn_fx_star_toss_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_star_toss_shrink, FX_SPRITE_STAR, 0, 0, 1, mirrored, 0,
                      gFxStarTossShrinkStart, 2);
}

void spawn_fx_puff_pair_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_pair_large, FX_SPRITE_PUFF, 3, 0, 2, mirrored, mirrored,
                      gFxPuffPairLargeStart, 2);
}

void spawn_fx_puff_pair_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_pair_medium, FX_SPRITE_PUFF, 2, 0, 2, mirrored, mirrored,
                      gFxPuffPairMediumStart, 2);
}

void spawn_fx_puff_pair_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_pair_small, FX_SPRITE_PUFF, 1, 0, 2, mirrored, mirrored,
                      gFxPuffPairSmallStart, 2);
}

void spawn_fx_puff_pair_tiny(u32 x, u32 y, u32 z, u32 mirrored)
{
    point_model_spawn(x, y, z, 0, fx_puff_pair_tiny, FX_SPRITE_PUFF, 0, 0, 2, mirrored, mirrored,
                      gFxPuffPairTinyStart, 2);
}

void fx_white_disc_grow(struct PointModel *obj)
{
    point_resize(obj, 64);
}
