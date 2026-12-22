/* Decaying and summed point effects, with the spawn table for the point-1 effects. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/particle_points.h"
#include "effect/point_model_decay45.h"
#include "effect/point_model_rem_step.h"
#include "effect/point_model_sum_rem.h"
#include "effect/point_model_tilt45.h"
#include "effect/point_model_turn_rem6.h"
#include "effect/point_model_turn_step.h"
#include "globals.h"

/*
 * Draws the object's point: it sits at its position plus the offset from its data (x mirrored when
 * obj->mirrored is set), and the zoom grows by zoomStep. zoomStep shrinks to 2/3 each frame, so the zoom
 * eases out.
 */
void fx_lightning_flat_grow_ease(struct PointModel *obj)
{
    u32 *data;
    s32 zoomStep;
    s32 zoom;
    struct Sprite *sprite;

    data = obj->data;
    zoomStep = *data++;
    zoom = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    zoom += zoomStep;
    zoomStep = (zoomStep * 2) / 3;
    sprite->scaleX = zoom;
    sprite->scaleY = zoom / 3;
    data = obj->data;
    *data++ = zoomStep;
    *data = zoom;
}

/*
 * Effect update: draws 1 piece at its offset from obj->data (mirrored in x if obj->mirrored is set) and grows
 * the sprite: the scale rises by its speed every frame and the speed drops to 4/5. obj->data: scale speed,
 * scale (8.8), then the piece's x, y, z (8.8).
 */
void fx_blue_disc_grow_ease(struct PointModel *obj)
{
    u32 *data;
    s32 scaleSpeed;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleSpeed = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleSpeed;
    scaleSpeed = scaleSpeed * 4 / 5;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleSpeed;
    *data = scale;
}

/* Effect update: draws one piece at its offset from the object (mirrored when obj->mirrored is set) while its
 * sprite grows by a speed that slows to 6/7 each frame; state is 2 words in obj->data (grow speed, sprite
 * scale), followed by the piece's offset (x, y, z). */
void fx_bolts_grow_ease(struct PointModel *obj)
{
    u32 *data;
    s32 growSpeed;
    u32 spriteScale;
    struct Sprite *sprite;

    data = obj->data;
    growSpeed = *data++;
    spriteScale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    spriteScale += growSpeed;
    growSpeed = growSpeed * 6 / 7;
    sprite->scaleX = spriteScale;
    sprite->scaleY = spriteScale;
    data = obj->data;
    *data++ = growSpeed;
    *data = spriteScale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and grows (or shrinks) the sprite's scale by a constant step each frame. obj->data
 * holds the step, the current scale, then the piece's offset (x, y, z). */
void fx_blue_disc_grow(struct PointModel *obj)
{
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleStep = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object (mirrored in X when
 * obj->mirrored is set) and grows its scale by a constant speed every frame. State in obj->data: the scale
 * speed, the scale, then the offset (x, y, z).
 */
void fx_bolts_grow(struct PointModel *obj)
{
    u32 *data;
    u32 scaleSpeed;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleSpeed = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleSpeed;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleSpeed;
    *data = scale;
}

/*
 * Draws the object's one point (an offset in 1/256 pixels from its position, mirrored when obj->mirrored is
 * set), then grows it: data[1] (the scale) gains data[0] (the constant growth rate). The sprite's x scale
 * gets the new scale, its y scale a third.
 */
void fx_lightning_flat_grow(struct PointModel *obj)
{
    u32 *data;
    u32 growth;
    s32 scale;
    struct Sprite *sprite;

    data = obj->data;
    growth = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += growth;
    sprite->scaleX = scale;
    sprite->scaleY = scale / 3;
    data = obj->data;
    *data++ = growth;
    *data = scale;
}

/*
 * Draws the object's one point (an offset in 1/256 pixels from its position, mirrored when obj->mirrored is
 * set), then grows it: data[1] (the scale) gains data[0] (the growth rate) each frame. The sprite's x scale
 * gets the new scale, its y scale half of it.
 */
void fx_gold_disc_flat_grow(struct PointModel *obj)
{
    u32 *data;
    u32 growth;
    s32 scale;
    struct Sprite *sprite;

    data = obj->data;
    growth = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += growth;
    sprite->scaleX = scale;
    sprite->scaleY = scale / 2;
    data = obj->data;
    *data++ = growth;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and grows (or shrinks) the sprite's scale by a constant step each frame. obj->data
 * holds the step, the current scale, then the piece's offset (x, y, z). */
void fx_gold_cross_grow(struct PointModel *obj)
{
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleStep = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and grows (or shrinks) the sprite's scale by a constant step each frame. obj->data
 * holds the step, the current scale, then the piece's offset (x, y, z). */
void fx_star_glint_grow(struct PointModel *obj)
{
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleStep = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object (mirrored in X when
 * obj->mirrored is set) and changes its scale by a fixed step every frame. State in obj->data: the scale
 * step, the scale, then the offset (x, y, z).
 */
void fx_gold_ring_grow(struct PointModel *obj)
{
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleStep = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/*
 * Effect update: draws 1 piece at its fixed offset while the sprite's scales up and spins: the scale (x and y
 * alike) grows by the zoom speed and the angle turns by 2/256 every frame (the other way when obj->mirrored
 * is set). State is 3 words in obj->data (zoom speed, scale, angle), then 3 words (x, y, z) for the piece.
 */
void fx_blue_cross_spin_grow(struct PointModel *obj)
{
    u32 *data;
    u32 zoomVel;
    u32 scale;
    s32 angle;
    struct Sprite *sprite;

    data = obj->data;
    zoomVel = *data++;
    scale = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += zoomVel;
    angle += 2;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    data = obj->data;
    *data++ = zoomVel;
    *data++ = scale;
    *data = angle;
}

/*
 * Effect update for one point that grows and spins: each frame the sprite's x/y scale (8.8) grows by the
 * scale speed and its angle turns by -4/256 of a turn (the other way when obj->mirrored is set). State in
 * obj->data: scale speed, scale, angle, then the point's offset (x, y, z).
 */
void fx_swirl_ring_spin_grow(struct PointModel *obj)
{
    u32 *data;
    u32 scaleSpeed;
    u32 scale;
    s32 angle;
    struct Sprite *sprite;

    data = obj->data;
    scaleSpeed = *data++;
    scale = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleSpeed;
    angle += -4;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    data = obj->data;
    *data++ = scaleSpeed;
    *data++ = scale;
    *data = angle;
}

/*
 * Draws a growing burst of 8 sprites. obj->data holds the burst's scale, scale velocity and
 * angle, then 8 x/y/z points. Each point is scaled by scale/256, rotated about the vertical
 * axis by the angle, tilted by a fixed angle (12/256 of a turn), mirrored when the object is
 * flipped, offset by the object's position and placed on screen through the camera.
 * Afterwards the burst grows by its velocity (which decays by 7/8); the angle stays the same.
 */
void fx_smoke_ring8_spread_fast(struct PointModel *obj)
{
    s32 scale;
    s32 scaleVel;
    s32 angle;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 8, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
    });
    scale += scaleVel;
    scaleVel = (scaleVel * 7) / 8;
    sprite->scaleX = 0x104;
    sprite->scaleY = 0x104;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = angle;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame), turned
 * by a fixed yaw, tilted by a fixed angle (12/256) and drawn 8 px higher; the sprite's size is set to 0x104.
 * State is 3 words in obj->data (scale, scale speed, yaw). */
void fx_smoke_ring8_spread_slow(struct PointModel *obj)
{
    s32 scale;
    s32 scaleSpeed;
    s32 yaw;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    yaw = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 8, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
    });
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    sprite->scaleX = 0x104;
    sprite->scaleY = 0x104;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data = yaw;
}

/* Pulse at 4 model points: each frame the zoom grows by its step and the step decays to 7/8.
   The points are scaled, turned a quarter turn about the vertical axis, tilted by a fixed angle
   (table index 12), lifted 8 pixels and placed; the sprite's scale is fixed at 0xF0. */
void fx_smoke_ring4_spread_small(struct PointModel *obj)
{
    s32 zoom;
    s32 step;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    step = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 4, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 64);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
    });
    zoom += step;
    step = (step * 7) / 8;
    sprite->scaleX = 0xF0;
    sprite->scaleY = 0xF0;
    data = obj->data;
    *data++ = zoom;
    *data = step;
}

// Spawns an effect object: the first three values are the position, the fourth is the kind;
// the rest goes on the stack.

extern const u32 gFxCyanRaysShrinkStart[];

extern const u32 gFxStormBallFlatGrowStart[];
extern const u32 gFxSpikyFlashGrowTinyStart[];
extern const u32 gFxSpikyFlashGrowLargeStart[];
extern const u32 gFxSpikyFlashGrowSmallStart[];
extern const u32 gFxSpikyFlashGrowMediumStart[];
extern const u32 gFxShockRingGrowSmallStart[];
extern const u32 gFxShockRingGrowLargeStart[];
extern const u32 gFxExplosionGrowStart[];
extern const u32 gFxFireRingGrowSmallStart[];
extern const u32 gFxFireRingGrowLargeStart[];
extern const u32 gFxFlaresGrowSmallStart[];
extern const u32 gFxFlaresGrowMediumStart[];
extern const u32 gFxFlaresGrowLargeStart[];
extern const u32 gFxExplosionGrowLongStart[];
extern const u32 gFxLightningFlatGrowEaseStart[];
extern const u32 gFxRedDiscSpinGrowStart[];
extern const u32 gFxRedDropsStart[];
extern const u32 gFxBlueDropsStart[];
extern const u32 gFxBlueDiscGrowEaseStart[];
extern const u32 gFxBoltsGrowEaseStart[];
extern const u32 gFxLightningFlatGrowStart[];
extern const u32 gFxGoldDiscFlatGrowStart[];
extern const u32 gFxFlatRingGrowStart[];
extern const u32 gFxSplashTallGrowStart[];
extern const u32 gFxSplashWideGrowStart[];
extern const u32 gFxGoldFlashShrinkLargeStart[];
extern const u32 gFxWhiteRingShrinkStart[];
extern const u32 gFxWhiteRaysShrinkStart[];
extern const u32 gFxGoldRaysShrinkStart[];
extern const u32 gFxBlueDiscGrowStart[];
extern const u32 gFxBoltsGrowStart[];
extern const u32 gFxGoldCrossGrowStart[];
extern const u32 gFxStarGlintGrowStart[];
extern const u32 gFxGoldRingGrowStart[];
extern const u32 gFxOrangeRaysGrowLargeStart[];
extern const u32 gFxOrangeRaysGrowSmallStart[];
extern const u32 gFxYellowDiscGrowStart[];
extern const u32 gFxSpikedRingFlatGrow1Start[];
extern const u32 gFxSpikedRingFlatGrow2Start[];
extern const u32 gFxSwirlRingSpinGrowStart[];
extern const u32 gFxBlueCrossSpinGrowStart[];
extern const u32 gFxYellowFlashShrinkStart[];
extern const u32 gFxBlueFlashShrinkLargeStart[];
extern const u32 gFxGoldFlashShrinkStart[];
extern const u32 gFxYellowRaysShrinkStart[];
extern const u32 gFxBlueFlashShrinkStart[];
extern const u32 gFxBlueRaysShrinkStart[];
extern const u32 gFxBlueDiscSpinShrinkStart[];
extern const u32 gFxSmokeRing4SpreadSmallStart[];
extern const u32 gFxGreenSmokeRing4SpreadStart[];
extern const u32 gFxWhiteTwinkleCircle4TurnStart[];
extern const u32 gFxGoldTwinkleCircle4TurnStart[];
extern const u32 gFxGoldTwinklePairSpreadStart[];
extern const u32 gFxWhiteTwinklePairSpreadStart[];
extern const u32 gFxGreenSparkPairSpreadStart[];
extern const u32 gFxRedSparkPairSpreadStart[];
extern const u32 gFxGreenSparkCircle3SpreadStart[];
extern const u32 gFxRedSparkCircle3SpreadStart[];
extern const u32 gFxGoldTwinkleCircle4SpreadStart[];
extern const u32 gFxWhiteTwinkleCircle4SpreadStart[];
extern const u32 gFxGreenSparkCircle4Spread1Start[];
extern const u32 gFxRedSparkCircle4Spread1Start[];
extern const u32 gFxGreenSparkCircle4Spread2Start[];
extern const u32 gFxRedSparkCircle4Spread2Start[];
extern const u32 gFxBlueSparkCircle5SpreadStart[];
extern const u32 gFxGoldTwinkleCircle6SpreadStart[];
extern const u32 gFxWhiteTwinkleCircle6SpreadStart[];
extern const u32 gFxBlueSparkCircle6SpreadStart[];
extern const u32 gFxYellowTwinkleCircle8SpreadStart[];
extern const u32 gFxGoldTwinkleCircle8SpreadStart[];
extern const u32 gFxWhiteTwinkleCircle8SpreadStart[];
extern const u32 gFxSmokeRing8SpreadFastStart[];
extern const u32 gFxSmokeRing8SpreadSlowStart[];
extern const u32 gFxYellowSparkCircle8SpreadStart[];
extern const u32 gFxBlueSparkCircle8Spread1Start[];
extern const u32 gFxBlueSparkCircle8Spread2Start[];
extern const u32 gFxStarTwinsShrink125Start[];
extern const u32 gFxStarTwinsShrink125FlipStart[];
extern const u32 gFxStarTwinsShrink140Start[];
extern const u32 gFxStarTwinsShrink140FlipStart[];
extern const u32 gFxStarTwinsShrink156Start[];
extern const u32 gFxStarTwinsShrink156FlipStart[];
extern const u32 gFxSparkleCircle6SpreadStart[];
extern const u32 gFxStarCircle6Spread125Start[];
extern const u32 gFxStarCircle6Spread140Start[];
extern const u32 gFxStarCircle6Spread156Start[];
extern const u32 gFxEmberCircle6SpreadStart[];
extern const u32 gFxSparkleCircle8SpreadStart[];
extern const u32 gFxBlueSparkRing8SpreadStart[];
extern const u32 gFxEmberCircle8SpreadStart[];
extern const u32 gFxBigEmberCircle8SpreadStart[];

/*
 * Draws the object's one point (an offset in 1/256 pixels from its position, mirrored when obj->mirrored is
 * set), then grows it: data[1] (the scale) gains data[0] (the constant growth rate). The sprite's x scale
 * gets the new scale + 0x20, its y scale the scale - 0x20.
 */
void fx_splash_wide_grow(struct PointModel *obj)
{
    u32 *data;
    u32 growth;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    growth = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += growth;
    sprite->scaleX = scale + 0x20;
    sprite->scaleY = scale + 0x20 - 0x40;
    data = obj->data;
    *data++ = growth;
    *data = scale;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when the
// object faces left) and grows the sprite by a fixed step each frame, drawn 0x20/256 narrower and 0x20/256
// taller than its scale. State in obj->data: the step, the scale, then the piece's x, y, z.
void fx_splash_tall_grow(struct PointModel *obj)
{
    u32 *data;
    u32 step;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    step = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += step;
    sprite->scaleX = scale - 0x20;
    sprite->scaleY = scale - 0x20 + 0x40;
    data = obj->data;
    *data++ = step;
    *data = scale;
}

/*
 * Draws the object's one point (an offset in 1/256 pixels from its position, mirrored when the object faces
 * left), then grows it: data[1] (the scale) gains data[0] (the growth rate) each frame. The sprite's x scale
 * gets the new scale, its y scale half of it.
 */
void fx_flat_ring_grow(struct PointModel *obj)
{
    u32 *data;
    u32 growth;
    s32 scale;
    struct Sprite *sprite;

    data = obj->data;
    growth = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += growth;
    sprite->scaleX = scale;
    sprite->scaleY = scale / 2;
    data = obj->data;
    *data++ = growth;
    *data = scale;
}

// One point whose sprite grows and turns: every frame its scale gains zoom (x scale = scale,
// y scale = scale / 3) and its angle is set to spin / 256 of a turn (the other way when mirrored).
// State in obj->data: zoom, scale, spin, then the point's x, y, z.
void fx_spiked_ring_flat_grow_1(struct PointModel *obj)
{
    u32 *data;
    u32 zoom;
    s32 scale;
    u32 spin;
    s32 angle;
    struct Sprite *sprite;

    data = obj->data;
    zoom = *data++;
    scale = *data++;
    spin = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += zoom;
    sprite->scaleX = scale;
    sprite->scaleY = scale / 3;
    angle = (obj->mirrored ? -spin : spin) << 8;
    sprite->rotation = angle;
    data = obj->data;
    *data++ = zoom;
    *data++ = scale;
    *data = spin;
}

/*
 * Draws one sprite that grows while held at a fixed angle. obj->data holds the growth per frame,
 * the size and the angle (256 to a turn), then one x/y/z point. The point is mirrored when the
 * object faces left, offset by the object's position and placed on screen through the camera.
 * Each frame the size grows; the sprite is size wide and size/3 high, turned by the angle
 * (mirrored too).
 */
void fx_spiked_ring_flat_grow_2(struct PointModel *obj)
{
    u32 *data;
    u32 growth;
    s32 size;
    u32 angle;
    s32 rotation;
    struct Sprite *sprite;

    data = obj->data;
    growth = *data++;
    size = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    size += growth;
    sprite->scaleX = size;
    sprite->scaleY = size / 3;
    rotation = (obj->mirrored ? -angle : angle) << 8;
    sprite->rotation = rotation;
    data = obj->data;
    *data++ = growth;
    *data++ = size;
    *data = angle;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object (mirrored in X when
 * obj->mirrored is set) and grows its scale by a constant speed every frame. State in obj->data: the scale
 * speed, the scale, then the offset (x, y, z).
 */
void fx_orange_rays_grow_large(struct PointModel *obj)
{
    u32 *data;
    u32 scaleSpeed;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleSpeed = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleSpeed;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleSpeed;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and grows (or shrinks) the sprite's scale by a constant step each frame. obj->data
 * holds the step, the current scale, then the piece's offset (x, y, z). */
void fx_orange_rays_grow_small(struct PointModel *obj)
{
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleStep = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object (mirrored in X when
 * obj->mirrored is set) and grows its scale by a constant speed every frame. State in obj->data: the scale
 * speed, the scale, then the offset (x, y, z).
 */
void fx_yellow_disc_grow(struct PointModel *obj)
{
    u32 *data;
    u32 scaleSpeed;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleSpeed = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += scaleSpeed;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleSpeed;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and shrinks the sprite's scale by a constant step each frame. obj->data holds the
 * step, the current scale, then the piece's offset (x, y, z). */
void fx_cyan_rays_shrink(struct PointModel *obj)
{
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;

    data = obj->data;
    scaleStep = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale -= scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/* Each of these starts one point model at (x, y, z), see fx_obj_spawn. */
void spawn_fx_cyan_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x11, fx_cyan_rays_shrink, 0x20B9, 0, 0, 1, mirrored, mirrored,
                 gFxCyanRaysShrinkStart, 2);
}

void spawn_fx_yellow_disc_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_yellow_disc_grow, 0x20B8, 1, 0, 1, mirrored, mirrored,
                 gFxYellowDiscGrowStart, 2);
}

void spawn_fx_orange_rays_grow_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_orange_rays_grow_small, 0x20B8, 0, 0, 1, mirrored, mirrored,
                 gFxOrangeRaysGrowSmallStart, 2);
}

void spawn_fx_orange_rays_grow_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x7, fx_orange_rays_grow_large, 0x20B8, 0, 0, 1, mirrored, mirrored,
                 gFxOrangeRaysGrowLargeStart, 2);
}

void spawn_fx_spiked_ring_flat_grow_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_spiked_ring_flat_grow_2, 0x20B7, 0, 0, 1, mirrored, 0,
                 gFxSpikedRingFlatGrow2Start, 3);
}

void spawn_fx_spiked_ring_flat_grow_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_spiked_ring_flat_grow_1, 0x20B7, 0, 0, 1, mirrored, 0,
                 gFxSpikedRingFlatGrow1Start, 3);
}

void spawn_fx_flat_ring_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_flat_ring_grow, 0x20B5, 1, 0, 1, mirrored, mirrored, gFxFlatRingGrowStart,
                 2);
}

void spawn_fx_splash_tall_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_splash_tall_grow, 0x20B6, 1, 0, 1, mirrored, mirrored,
                 gFxSplashTallGrowStart, 2);
}

void spawn_fx_splash_wide_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_splash_wide_grow, 0x20B6, 2, 0, 1, mirrored, mirrored,
                 gFxSplashWideGrowStart, 2);
}

void spawn_fx_smoke_ring4_spread_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_smoke_ring4_spread_small, 0x20B6, 0, 0, 4, mirrored, 0,
                 gFxSmokeRing4SpreadSmallStart, 2);
}

void spawn_fx_smoke_ring8_spread_slow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_smoke_ring8_spread_slow, 0x20B6, 0, 0, 8, mirrored, 0,
                 gFxSmokeRing8SpreadSlowStart, 3);
}

void spawn_fx_smoke_ring8_spread_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_smoke_ring8_spread_fast, 0x20B6, 0, 0, 8, mirrored, 0,
                 gFxSmokeRing8SpreadFastStart, 3);
}

void spawn_fx_swirl_ring_spin_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xD, fx_swirl_ring_spin_grow, 0x20B5, 0, 0, 1, mirrored, mirrored,
                 gFxSwirlRingSpinGrowStart, 3);
}

void spawn_fx_blue_cross_spin_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_blue_cross_spin_grow, 0x20B4, 1, 0, 1, mirrored, mirrored,
                 gFxBlueCrossSpinGrowStart, 3);
}

void spawn_fx_gold_ring_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xB, fx_gold_ring_grow, 0x20B4, 2, 0, 1, mirrored, mirrored, gFxGoldRingGrowStart,
                 2);
}

void spawn_fx_star_glint_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x5, fx_star_glint_grow, 0x20B4, 0, 0, 1, mirrored, mirrored, gFxStarGlintGrowStart,
                 2);
}

void spawn_fx_gold_cross_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x5, fx_gold_cross_grow, 0x20B3, 1, 0, 1, mirrored, mirrored, gFxGoldCrossGrowStart,
                 2);
}

void spawn_fx_gold_disc_flat_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_gold_disc_flat_grow, 0x20B3, 0, 0, 1, mirrored, mirrored,
                 gFxGoldDiscFlatGrowStart, 2);
}

void spawn_fx_lightning_flat_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_lightning_flat_grow, 0x20B0, 4, 0, 1, mirrored, mirrored,
                 gFxLightningFlatGrowStart, 2);
}

void spawn_fx_bolts_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_bolts_grow, 0x20B0, 3, 0, 1, mirrored, mirrored, gFxBoltsGrowStart, 2);
}

void spawn_fx_blue_disc_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xD, fx_blue_disc_grow, 0x20B0, 2, 0, 1, mirrored, mirrored, gFxBlueDiscGrowStart,
                 2);
}

void spawn_fx_bolts_grow_ease(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x19, fx_bolts_grow_ease, 0x20B0, 3, 0, 1, mirrored, mirrored,
                 gFxBoltsGrowEaseStart, 2);
}

void spawn_fx_blue_disc_grow_ease(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x21, fx_blue_disc_grow_ease, 0x20B0, 2, 0, 1, mirrored, mirrored,
                 gFxBlueDiscGrowEaseStart, 2);
}

void spawn_fx_lightning_flat_grow_ease(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x19, fx_lightning_flat_grow_ease, 0x20B0, 4, 0, 1, mirrored, mirrored,
                 gFxLightningFlatGrowEaseStart, 2);
}

void spawn_fx_storm_ball_flat_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x19, fx_storm_ball_flat_grow, 0x20B0, 1, 0, 1, mirrored, mirrored,
                 gFxStormBallFlatGrowStart, 2);
}

void spawn_fx_blue_spark_ring8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xB, fx_blue_spark_ring8_spread, 0x20B0, 0, 0, 8, mirrored, mirrored,
                 gFxBlueSparkRing8SpreadStart, 2);
}

void spawn_fx_explosion_grow_long(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x11, fx_explosion_grow_long, 0x20AF, 2, 0, 1, mirrored, mirrored,
                 gFxExplosionGrowLongStart, 2);
}

void spawn_fx_flares_grow_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_flares_grow_large, 0x20AF, 3, 0, 1, mirrored, mirrored,
                 gFxFlaresGrowLargeStart, 2);
}

void spawn_fx_flares_grow_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_flares_grow_medium, 0x20AF, 3, 0, 1, mirrored, mirrored,
                 gFxFlaresGrowMediumStart, 2);
}

void spawn_fx_flares_grow_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_flares_grow_small, 0x20AF, 3, 0, 1, mirrored, mirrored,
                 gFxFlaresGrowSmallStart, 2);
}

void spawn_fx_fire_ring_grow_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_fire_ring_grow_large, 0x20AF, 1, 0, 1, mirrored, mirrored,
                 gFxFireRingGrowLargeStart, 2);
}

void spawn_fx_fire_ring_grow_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_fire_ring_grow_small, 0x20AF, 1, 0, 1, mirrored, mirrored,
                 gFxFireRingGrowSmallStart, 2);
}

void spawn_fx_explosion_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xD, fx_explosion_grow, 0x20AF, 2, 0, 1, mirrored, mirrored, gFxExplosionGrowStart,
                 2);
}

void spawn_fx_big_ember_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xB, fx_big_ember_circle8_spread, 0x20AF, 4, 0, 8, mirrored, mirrored,
                 gFxBigEmberCircle8SpreadStart, 2);
}

void spawn_fx_ember_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xB, fx_ember_circle8_spread, 0x20AF, 0, 0, 8, mirrored, mirrored,
                 gFxEmberCircle8SpreadStart, 2);
}

void spawn_fx_ember_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xB, fx_ember_circle6_spread, 0x20AF, 0, 0, 6, mirrored, mirrored,
                 gFxEmberCircle6SpreadStart, 2);
}

void spawn_fx_shock_ring_grow_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x5, fx_shock_ring_grow_large, 0x20AE, 2, 0, 1, mirrored, mirrored,
                 gFxShockRingGrowLargeStart, 2);
}

void spawn_fx_shock_ring_grow_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x5, fx_shock_ring_grow_small, 0x20AE, 2, 0, 1, mirrored, mirrored,
                 gFxShockRingGrowSmallStart, 2);
}

void spawn_fx_spiky_flash_grow_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_spiky_flash_grow_medium, 0x20AE, 1, 0, 1, mirrored, mirrored,
                 gFxSpikyFlashGrowMediumStart, 2);
}

void spawn_fx_spiky_flash_grow_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_spiky_flash_grow_small, 0x20AE, 1, 0, 1, mirrored, mirrored,
                 gFxSpikyFlashGrowSmallStart, 2);
}

void spawn_fx_star_circle6_spread_156(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_star_circle6_spread_156, 0x207D, 10, 0, 6, mirrored, mirrored,
                 gFxStarCircle6Spread156Start, 3);
}

void spawn_fx_star_circle6_spread_140(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_star_circle6_spread_140, 0x207D, 10, 0, 6, mirrored, mirrored,
                 gFxStarCircle6Spread140Start, 3);
}

void spawn_fx_star_circle6_spread_125(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_star_circle6_spread_125, 0x207D, 10, 0, 6, mirrored, mirrored,
                 gFxStarCircle6Spread125Start, 3);
}

void spawn_fx_spiky_flash_grow_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_spiky_flash_grow_large, 0x20AE, 1, 0, 1, mirrored, mirrored,
                 gFxSpikyFlashGrowLargeStart, 2);
}

void spawn_fx_spiky_flash_grow_tiny(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x9, fx_spiky_flash_grow_tiny, 0x20AE, 1, 0, 1, mirrored, mirrored,
                 gFxSpikyFlashGrowTinyStart, 2);
}

void spawn_fx_sparkle_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_sparkle_circle8_spread, 0x20AE, 0, 0, 8, mirrored, mirrored,
                 gFxSparkleCircle8SpreadStart, 2);
}

void spawn_fx_sparkle_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_sparkle_circle6_spread, 0x20AE, 0, 0, 6, mirrored, mirrored,
                 gFxSparkleCircle6SpreadStart, 2);
}

void spawn_fx_star_twins_shrink_156_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_star_twins_shrink_156_flip, 0x207D, 13, 0, 1, mirrored, mirrored,
                 gFxStarTwinsShrink156FlipStart, 2);
}

void spawn_fx_star_twins_shrink_156(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_star_twins_shrink_156, 0x207D, 13, 0, 1, mirrored, 0,
                 gFxStarTwinsShrink156Start, 2);
}

void spawn_fx_star_twins_shrink_140_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_star_twins_shrink_140_flip, 0x207D, 13, 0, 1, mirrored, mirrored,
                 gFxStarTwinsShrink140FlipStart, 2);
}

void spawn_fx_star_twins_shrink_140(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_star_twins_shrink_140, 0x207D, 13, 0, 1, mirrored, 0,
                 gFxStarTwinsShrink140Start, 2);
}

void spawn_fx_star_twins_shrink_125_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_star_twins_shrink_125_flip, 0x207D, 13, 0, 1, mirrored, mirrored,
                 gFxStarTwinsShrink125FlipStart, 2);
}

void spawn_fx_star_twins_shrink_125(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_star_twins_shrink_125, 0x207D, 13, 0, 1, mirrored, 0,
                 gFxStarTwinsShrink125Start, 2);
}

void spawn_fx_red_disc_spin_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x25, fx_red_disc_spin_grow, 0x20AC, 0, 0, 1, mirrored, mirrored,
                 gFxRedDiscSpinGrowStart, 3);
}

void spawn_fx_blue_disc_spin_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x25, fx_blue_disc_spin_shrink, 0x20AC, 1, 0, 1, mirrored, mirrored,
                 gFxBlueDiscSpinShrinkStart, 3);
}

void spawn_fx_blue_drops(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, fx_blue_drops, 0x20AC, 3, 0, 1, mirrored, mirrored, gFxBlueDropsStart, 1);
}

void spawn_fx_red_drops(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, fx_red_drops, 0x20AC, 2, 0, 1, mirrored, mirrored, gFxRedDropsStart, 1);
}

void spawn_fx_green_smoke_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_green_smoke_ring4_spread, 0x20AB, 0, 0, 4, mirrored, 0,
                 gFxGreenSmokeRing4SpreadStart, 3);
}

void spawn_fx_yellow_twinkle_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_yellow_twinkle_circle8_spread, 0x20AA, 0, 0, 8, mirrored, mirrored,
                 gFxYellowTwinkleCircle8SpreadStart, 2);
}

void spawn_fx_yellow_spark_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_yellow_spark_circle8_spread, 0x20AA, 1, 0, 8, mirrored, mirrored,
                 gFxYellowSparkCircle8SpreadStart, 4);
}

void spawn_fx_yellow_flash_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, fx_yellow_flash_shrink, 0x20AA, 2, 0, 1, mirrored, mirrored,
                 gFxYellowFlashShrinkStart, 2);
}

void spawn_fx_yellow_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xB, fx_yellow_rays_shrink, 0x20AA, 3, 0, 1, mirrored, mirrored,
                 gFxYellowRaysShrinkStart, 2);
}

void spawn_fx_gold_twinkle_circle4_turn(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_gold_twinkle_circle4_turn, 0x20A8, 0, 0, 4, mirrored, mirrored,
                 gFxGoldTwinkleCircle4TurnStart, 3);
}

void spawn_fx_white_twinkle_circle4_turn(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_white_twinkle_circle4_turn, 0x20A9, 0, 0, 4, mirrored, mirrored,
                 gFxWhiteTwinkleCircle4TurnStart, 3);
}

void spawn_fx_white_ring_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, fx_white_ring_shrink, 0x20A9, 1, 0, 1, mirrored, mirrored,
                 gFxWhiteRingShrinkStart, 2);
}

void spawn_fx_white_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x11, fx_white_rays_shrink, 0x20A9, 2, 0, 1, mirrored, mirrored,
                 gFxWhiteRaysShrinkStart, 2);
}

void spawn_fx_gold_twinkle_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_gold_twinkle_circle8_spread, 0x20A8, 0, 0, 8, mirrored, mirrored,
                 gFxGoldTwinkleCircle8SpreadStart, 2);
}

void spawn_fx_red_spark_circle4_spread_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_red_spark_circle4_spread_2, 0x20A8, 4, 0, 4, mirrored, mirrored,
                 gFxRedSparkCircle4Spread2Start, 4);
}

void spawn_fx_green_spark_circle4_spread_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_green_spark_circle4_spread_2, 0x20A8, 1, 0, 4, mirrored, mirrored,
                 gFxGreenSparkCircle4Spread2Start, 4);
}

void spawn_fx_gold_flash_shrink_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, fx_gold_flash_shrink_large, 0x20A8, 2, 0, 1, mirrored, mirrored,
                 gFxGoldFlashShrinkLargeStart, 2);
}

void spawn_fx_gold_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xB, fx_gold_rays_shrink, 0x20A8, 3, 0, 1, mirrored, mirrored,
                 gFxGoldRaysShrinkStart, 2);
}

void spawn_fx_gold_twinkle_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_gold_twinkle_circle6_spread, 0x20A8, 0, 0, 6, mirrored, mirrored,
                 gFxGoldTwinkleCircle6SpreadStart, 2);
}

void spawn_fx_red_spark_circle4_spread_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_red_spark_circle4_spread_1, 0x20A8, 4, 0, 4, mirrored, mirrored,
                 gFxRedSparkCircle4Spread1Start, 4);
}

void spawn_fx_green_spark_circle4_spread_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_green_spark_circle4_spread_1, 0x20A8, 1, 0, 4, mirrored, mirrored,
                 gFxGreenSparkCircle4Spread1Start, 4);
}

void spawn_fx_gold_twinkle_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_gold_twinkle_circle4_spread, 0x20A8, 0, 0, 4, mirrored, mirrored,
                 gFxGoldTwinkleCircle4SpreadStart, 2);
}

void spawn_fx_red_spark_circle3_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_red_spark_circle3_spread, 0x20A8, 4, 0, 3, mirrored, mirrored,
                 gFxRedSparkCircle3SpreadStart, 4);
}

void spawn_fx_green_spark_circle3_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_green_spark_circle3_spread, 0x20A8, 1, 0, 3, mirrored, mirrored,
                 gFxGreenSparkCircle3SpreadStart, 4);
}

void spawn_fx_gold_twinkle_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_gold_twinkle_pair_spread, 0x20A8, 0, 0, 2, mirrored, mirrored,
                 gFxGoldTwinklePairSpreadStart, 2);
}

void spawn_fx_red_spark_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_red_spark_pair_spread, 0x20A8, 4, 0, 2, mirrored, mirrored,
                 gFxRedSparkPairSpreadStart, 4);
}

void spawn_fx_green_spark_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_green_spark_pair_spread, 0x20A8, 1, 0, 2, mirrored, mirrored,
                 gFxGreenSparkPairSpreadStart, 4);
}

void spawn_fx_gold_flash_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, fx_gold_flash_shrink, 0x20A8, 2, 0, 1, mirrored, mirrored,
                 gFxGoldFlashShrinkStart, 2);
}

void spawn_fx_white_twinkle_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_white_twinkle_circle8_spread, 0x20A7, 0, 0, 8, mirrored, mirrored,
                 gFxWhiteTwinkleCircle8SpreadStart, 2);
}

void spawn_fx_blue_spark_circle8_spread_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_blue_spark_circle8_spread_2, 0x20A7, 1, 0, 8, mirrored, mirrored,
                 gFxBlueSparkCircle8Spread2Start, 4);
}

void spawn_fx_blue_flash_shrink_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, fx_blue_flash_shrink_large, 0x20A7, 2, 0, 1, mirrored, mirrored,
                 gFxBlueFlashShrinkLargeStart, 2);
}

void spawn_fx_blue_rays_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xB, fx_blue_rays_shrink, 0x20A7, 3, 0, 1, mirrored, mirrored,
                 gFxBlueRaysShrinkStart, 2);
}

void spawn_fx_white_twinkle_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_white_twinkle_circle6_spread, 0x20A7, 0, 0, 6, mirrored, mirrored,
                 gFxWhiteTwinkleCircle6SpreadStart, 2);
}

void spawn_fx_blue_spark_circle8_spread_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_blue_spark_circle8_spread_1, 0x20A7, 1, 0, 8, mirrored, mirrored,
                 gFxBlueSparkCircle8Spread1Start, 4);
}

void spawn_fx_white_twinkle_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_white_twinkle_circle4_spread, 0x20A7, 0, 0, 4, mirrored, mirrored,
                 gFxWhiteTwinkleCircle4SpreadStart, 2);
}

void spawn_fx_blue_spark_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_blue_spark_circle6_spread, 0x20A7, 1, 0, 6, mirrored, mirrored,
                 gFxBlueSparkCircle6SpreadStart, 4);
}

void spawn_fx_white_twinkle_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x0, fx_white_twinkle_pair_spread, 0x20A7, 0, 0, 2, mirrored, mirrored,
                 gFxWhiteTwinklePairSpreadStart, 2);
}

void spawn_fx_blue_spark_circle5_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_blue_spark_circle5_spread, 0x20A7, 1, 0, 5, mirrored, mirrored,
                 gFxBlueSparkCircle5SpreadStart, 4);
}

void spawn_fx_blue_flash_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, fx_blue_flash_shrink, 0x20A7, 2, 0, 1, mirrored, mirrored,
                 gFxBlueFlashShrinkStart, 2);
}
