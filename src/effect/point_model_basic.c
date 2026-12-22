/* Basic point and model effect updates, and the large block of spawn functions for the point-model
 * effects. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/particle_points.h"
#include "effect/point_model_basic.h"
#include "effect/point_model_bounce_rise.h"
#include "effect/point_model_drift_grow.h"
#include "effect/point_model_drift_hop.h"
#include "effect/point_model_glide_sink.h"
#include "effect/point_model_height_turn.h"
#include "effect/point_model_jump_spring.h"
#include "effect/point_model_quarter_turn.h"
#include "effect/point_model_spring_bounce.h"
#include "effect/point_model_swing_spin.h"
#include "effect/point_model_accel_tilt.h"
#include "effect/point_model_bounce_turn.h"
#include "effect/point_model_drift_fixed.h"
#include "effect/point_model_shrink_oam.h"
#include "effect/point_model_tilt_zoom.h"
#include "effect/point_model_zoom_accel.h"
#include "effect/point_model_zoom_fall.h"
#include "globals.h"

/* Draws a five-point model that spins and zooms: each point is scaled by zoom, turned by yaw
   and then tilted by a fixed angle, moved to the object's position and placed as an OAM point.
   The spin state (zoom, yaw, offset) is then advanced and written back to obj->data. */
void fx_white_speck_ring5_spin_up(struct PointModel *obj)
{
    s32 zoom;
    s32 zoomVel;
    s32 yaw;
    s32 offY;
    s32 offVel;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    yaw = *data++;
    offY = *data++;
    offVel = *data++;
    MODEL_DRAW(obj, obj->sprite, data, 5, {
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 12);
        y += offY;
    });
    zoom += zoomVel;
    yaw += 8;
    offY -= offVel;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomVel;
    *data++ = yaw;
    *data++ = offY;
    *data = offVel;
}

/*
 * Effect update: draws 1 piece that falls. Its y offset grows by the y speed, which grows by 0x40 every frame
 * (gravity); its x offset grows by the x speed. obj->mirrored mirrors it in x, and the sprite's y scale is
 * set to 0xFF00 (flipped). State is 4 words in obj->data (y offset, y speed, x offset, x speed), then 3 words
 * (x, y, z) for the piece.
 */
void fx_goomba_knocked_off(struct PointModel *obj)
{
    u32 *data;
    s32 velX;
    struct Sprite *sprite;
    s32 offY;
    s32 velY;
    s32 offX;

    data = obj->data;
    offY = *data++;
    velY = *data++;
    offX = *data++;
    velX = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 1, {
        y += offY;
        x += offX;
    });
    offY += velY;
    velY += 0x40;
    offX += velX;
    sprite->scaleY = 0xFF00;
    data = obj->data;
    *data++ = offY;
    *data++ = velY;
    *data++ = offX;
    *data = velX;
}

/*
 * Effect update, a copy of fx_goomba_knocked_off for another effect: draws 1 piece that falls. Its y offset grows by
 * the y speed, which grows by 0x40 every frame (gravity); its x offset grows by the x speed. obj->mirrored
 * mirrors it in x, and the sprite's y scale is set to 0xFF00 (flipped). State is 4 words in obj->data (y
 * offset, y speed, x offset, x speed), then 3 words (x, y, z) for the piece.
 */
void fx_spiny_knocked_off(struct PointModel *obj)
{
    u32 *data;
    s32 velX;
    struct Sprite *sprite;
    s32 offY;
    s32 velY;
    s32 offX;

    data = obj->data;
    offY = *data++;
    velY = *data++;
    offX = *data++;
    velX = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 1, {
        y += offY;
        x += offX;
    });
    offY += velY;
    velY += 0x40;
    offX += velX;
    sprite->scaleY = 0xFF00;
    data = obj->data;
    *data++ = offY;
    *data++ = velY;
    *data++ = offX;
    *data = velX;
}

// One point that flies off, falls (gravity 0x40 per frame) and bounces while it spins 16/256 of a turn per
// frame (the other way when mirrored). On each landing (yOff > 0) its x speed halves and it bounces back up
// at bounceSpeed pixels per frame, which loses 1 per bounce until 0. State in obj->data: xOff, xVel, yOff,
// yVel, bounceSpeed (negative = up), angle, then the offset (x, y, z).
void fx_mace_bounce_away(struct PointModel *obj)
{
    u32 *data;
    s32 xOff;
    s32 xVel;
    s32 angle;
    struct Sprite *sprite;
    s32 yOff;
    s32 yVel;
    s32 bounceSpeed;

    data = obj->data;
    xOff = *data++;
    xVel = *data++;
    yOff = *data++;
    yVel = *data++;
    bounceSpeed = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE_AT(obj, sprite, data, xOff, yOff);
    xOff += xVel;
    yOff += yVel;
    yVel += 0x40;
    if (yOff > 0)
    {
        /* landed: bounce */
        xVel = xVel / 2;
        yOff = 0;
        bounceSpeed++;
        if (bounceSpeed > 0)
        {
            bounceSpeed = 0;
        }
        yVel = bounceSpeed << 8;
    }
    angle += 0x10;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    data = obj->data;
    *data++ = xOff;
    *data++ = xVel;
    *data++ = yOff;
    *data++ = yVel;
    *data++ = bounceSpeed;
    *data = angle;
}

/*
 * Draws one point of a sprite that grows flattened: obj->data holds the sprite's scale (8.8) and one
 * x/y/z point (24.8 fixed point), placed on screen like its neighbours (mirrored when flipped, offset
 * by the object's position, through the camera). The scale then grows by 0x20 per frame and goes to
 * the record as x scale, with the y scale 0xC0 below it.
 */
void fx_sunburst_flat_grow(struct PointModel *obj)
{
    u32 *data;
    struct Sprite *sprite;
    s32 scale;

    data = obj->data;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += 0x20;
    sprite->scaleX = scale;
    sprite->scaleY = scale - 0xC0;
    data = obj->data;
    *data = scale;
}

// Spawns a point-model object. Parameters 5 to 13 are passed on the stack as one block.

extern const u32 gFxCrossFlashSpinShrinkStart[];
extern const u32 gFxLilacSmokeCircle6SpreadStart[];
extern const u32 gFxLilacSmokeCircle4SpreadStart[];
extern const u32 gFxLilacSmokeCircle8SpreadStart[];
extern const u32 gFxDustRing10SwirlStart[];
extern const u32 gFxBlueOrbChargeStart[];
extern const u32 gFxBigStarCircle6SpinStart[];

// Places the one point in the object's data (an 8.8 offset, mirrored when the object is flipped) at
// the object's position, through the camera, and draws the sprite at half size (scale 0x80).
void fx_light_ball_half_1(struct PointModel *obj)
{
    u32 *data;
    struct Sprite *sprite;

    data = obj->data;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    sprite->scaleX = 0x80;
    sprite->scaleY = 0x80;
}

// Same code as fx_light_ball_half_1: draws one point at the object's position plus the (x, y, z) offset in
// obj->data (8.8 fixed point, x mirrored when obj->mirrored is set), then sets the sprite's scale
// (scaleX/scaleY) to half size (0x80).
void fx_light_ball_half_2(struct PointModel *obj)
{
    u32 *data;
    struct Sprite *sprite;

    data = obj->data;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    sprite->scaleX = 0x80;
    sprite->scaleY = 0x80;
}

// Draws the one point in the object's data (an 8.8 (x, y, z) offset, x mirrored when obj->mirrored is set) at
// the object's position, through the camera. Unlike fx_light_ball_half_1 it leaves the sprite's scale alone.
void fx_light_ball_1(struct PointModel *obj)
{
    u32 *data;

    data = obj->data;
    MODEL_DRAW_ONE(obj, obj->sprite, data);
}

// Same code as fx_light_ball_1: draws the one point in the object's data (an 8.8 (x, y, z) offset, x mirrored
// when obj->mirrored is set) at the object's position, through the camera.
void fx_light_ball_2(struct PointModel *obj)
{
    u32 *data;

    data = obj->data;
    MODEL_DRAW_ONE(obj, obj->sprite, data);
}

// Same code as fx_light_ball_1: draws the one point in the object's data (an 8.8 (x, y, z) offset, x mirrored
// when obj->mirrored is set) at the object's position, through the camera.
void fx_light_ball_3(struct PointModel *obj)
{
    u32 *data;

    data = obj->data;
    MODEL_DRAW_ONE(obj, obj->sprite, data);
}

/*
 * Draws 1 sprite that falls to the floor. obj->data holds a y offset and a y speed, then one x/y/z
 * point (8.8 fixed). The point is lifted by the offset, mirrored when the object is flipped, offset
 * by the object's position and placed on screen through the camera. Each frame the offset moves by
 * the speed and stops at 0 (the floor), and the speed grows by the gravity 0x40.
 */
void fx_crown_drop(struct PointModel *obj)
{
    u32 *data;
    s32 fallY;
    s32 fallSpeed;

    data = obj->data;
    fallY = *data++;
    fallSpeed = *data++;
    MODEL_DRAW_ONE_AT(obj, obj->sprite, data, 0, fallY);
    fallY += fallSpeed;
    if (fallY > 0)
    {
        fallY = 0;
    }
    fallSpeed += 0x40;
    data = obj->data;
    *data++ = fallY;
    *data = fallSpeed;
}

// One point that bounces: x and y move by their velocities (gravity 0x20), the floor at y = -0x800 starts a
// new bounce with speed bounce * 0x100 (bounce rises to 0), and the angle (sprite->rotation) turns by 6 per
// frame. The state is written back to the object's data.
void fx_crown_bounce_away(struct PointModel *obj)
{
    s32 xOff;
    s32 velX;
    s32 angle;
    struct Sprite *sprite;
    u32 *data;
    s32 yOff;
    s32 velY;
    s32 bounce;

    data = obj->data;
    xOff = *data++;
    velX = *data++;
    yOff = *data++;
    velY = *data++;
    bounce = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE_AT(obj, sprite, data, xOff, yOff);
    xOff += velX;
    yOff += velY;
    velY += 0x20;
    if (yOff > -0x800)
    {
        /* hit the floor: bounce */
        yOff = -0x800;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        velY = bounce << 8;
    }
    angle += 6;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    data = obj->data;
    *data++ = xOff;
    *data++ = velX;
    *data++ = yOff;
    *data++ = velY;
    *data++ = bounce;
    *data = angle;
}

/* Effect update: draws 6 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis, with the sprites drawn at double size; state
   is 2 words in obj->data (scale, scale speed), followed by each piece's offset (x, y, z). */
void fx_smoke_circle6_spread(struct PointModel *obj)
{
    struct Sprite *sprite;
    s32 scale;
    s32 scaleSpeed;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 6, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
    });
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data++ = scale;
    *data = scaleSpeed;
}

/*
 * Draws 6 sprites that spread out, spin and grow. obj->data holds a scale, its growth per frame, a turn angle
 * (256 to a turn) and the sprites' size, then 6 x/y/z points. Each point is scaled by scale/256, turned about
 * the vertical axis, tipped a quarter turn about the x axis, mirrored when the object is flipped, offset by
 * the object's position and placed on screen through the camera. Each frame the scale grows, the angle turns
 * back by 3 and the size (sprite->scaleX/scaleY) grows by 8 up to 0x200.
 */
void fx_big_star_circle6_spin(struct PointModel *obj)
{
    s32 scale;
    s32 scaleStep;
    s32 angle;
    s32 size;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    angle = *data++;
    size = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 6, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 64);
    });
    scale += scaleStep;
    angle -= 3;
    size += 8;
    if (size > 0x200)
    {
        size = 0x200;
    }
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = angle;
    *data = size;
}

// Draws 1 sprite at its point that pops in: obj->data holds the sprite's scale (8.8) and its growth per
// frame, then 1 x/y/z point. The scale grows by the rate; past 1.5 (0x180) the rate drops by 1 a frame, so it
// overshoots and shrinks back, and once shrinking it stops at 1:1 (0x100). The scale goes to the sprite's x
// and y scale.
void fx_blue_orb_charge(struct PointModel *obj)
{
    u32 *data;
    struct Sprite *sprite;
    s32 scale;
    s32 growth;

    data = obj->data;
    scale = *data++;
    growth = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    scale += growth;
    if (scale > 0x180)
    {
        growth--;
    }
    if (growth < 0 && scale <= 0xFF)
    {
        scale = 0x100;
    }
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scale;
    *data = growth;
}

/* Effect update: draws 10 pieces that spread out at a steady speed (scale grows by the same step
   every frame), spin around the vertical axis (2/256 a frame) and are tilted by the fixed angle
   12/256 around the x axis; state is 3 words in obj->data (scale, scale speed, spin). */
void fx_dust_ring10_swirl(struct PointModel *obj)
{
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    spin = *data++;
    MODEL_DRAW(obj, obj->sprite, data, 10, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
    });
    scale += scaleSpeed;
    spin += 2;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data = spin;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped a quarter turn (64/256) around the x axis, with sprites at double size; state is 2 words in
   obj->data (scale, scale speed). */
void fx_lilac_smoke_circle8_spread(struct PointModel *obj)
{
    struct Sprite *sprite;
    s32 scale;
    s32 scaleSpeed;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 8, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
    });
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data++ = scale;
    *data = scaleSpeed;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped a quarter turn (64/256) around the x axis and then an eighth turn (32/256) around the
   z axis, with sprites at double size; state is 2 words in obj->data (scale, scale speed). */
void fx_lilac_smoke_circle4_spread(struct PointModel *obj)
{
    s32 scale;
    s32 scaleSpeed;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 4, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, 32);
    });
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data++ = scale;
    *data = scaleSpeed;
}

/* Effect update: draws 6 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis, with the sprites drawn at double size; state
   is 2 words in obj->data (scale, scale speed), followed by each piece's offset (x, y, z). */
void fx_lilac_smoke_circle6_spread(struct PointModel *obj)
{
    struct Sprite *sprite;
    s32 scale;
    s32 scaleSpeed;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 6, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
    });
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data++ = scale;
    *data = scaleSpeed;
}

/* One point that spins while it shrinks: obj->data holds the rotation angle (1/256 turns) and the x/y scale
 * (8.8), then the point's 3 offset words. Every frame the angle grows by 0x10 and the scale drops by 8;
 * obj->mirrored turns the rotation and the x offset the other way. */
void fx_cross_flash_spin_shrink(struct PointModel *obj)
{
    u32 *data;
    struct Sprite *sprite;
    s32 angle;
    s32 scale;

    data = obj->data;
    angle = *data++;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    angle += 0x10;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    scale -= 8;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = angle;
    *data = scale;
}

/* Each of these starts one point model at (x, y, z), see fx_obj_spawn. */
void spawn_fx_cross_flash_spin_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x20, fx_cross_flash_spin_shrink, 0x4027, 0, 0, 1, mirrored, mirrored,
                 gFxCrossFlashSpinShrinkStart, 2);
}

void spawn_fx_lilac_smoke_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_lilac_smoke_circle6_spread, 0x415D, 1, 0, 6, mirrored, 0,
                 gFxLilacSmokeCircle6SpreadStart, 2);
}

void spawn_fx_lilac_smoke_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_lilac_smoke_circle4_spread, 0x415D, 1, 0, 4, mirrored, 0,
                 gFxLilacSmokeCircle4SpreadStart, 2);
}

void spawn_fx_lilac_smoke_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_lilac_smoke_circle8_spread, 0x415D, 1, 0, 8, mirrored, 0,
                 gFxLilacSmokeCircle8SpreadStart, 2);
}

void spawn_fx_dust_ring10_swirl(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_ring10_swirl, 0x415B, 5, 0, 0xA, mirrored, 0, gFxDustRing10SwirlStart,
                 3);
}

void spawn_fx_blue_orb_charge(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x8D, fx_blue_orb_charge, 0x402B, 1, 0, 1, mirrored, mirrored,
                 gFxBlueOrbChargeStart, 2);
}

void spawn_fx_big_star_circle6_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, fx_big_star_circle6_spin, 0x404D, 0, 0, 6, mirrored, mirrored,
                 gFxBigStarCircle6SpinStart, 4);
}

// Spawns a point-model object. Parameters 5 to 13 are passed on the stack as one block:
// callback, attribute, mode, a zero word, point count, two flag words, start data, count.

extern const u32 gFxSandoonLandStart[];
extern const u32 gFxSandoonLandTurnedStart[];
extern const u32 gFxSandoonJumpTurnedStart[];
extern const u32 gFxSandoonTurnBackStart[];
extern const u32 gFxSandoonTurnOverStart[];
extern const u32 gFxSmallStarRing6HopStart[];
extern const u32 gFxSmallStarCircle8GatherStart[];
extern const u32 gFxSmallStarCircle8PulseStart[];
extern const u32 gFxSmokeRing8SwirlSmallStart[];
extern const u32 gFxSmokeRing8SwirlMediumStart[];
extern const u32 gFxSmokeRing8SwirlLargeStart[];
extern const u32 gFxMaceBounceAwayStart[];
extern const u32 gFxCoinDropBounceStart[];
extern const u32 gFxCoinTossBounceStart[];
extern const u32 gFxCrownBounceAwayStart[];
extern const u32 gFxCoinTossBounceShortStart[];
extern const u32 gFxCoinSpray10BounceStart[];
extern const u32 gFxBlueCoinBounceAwayStart[];
extern const u32 gFxCoinBounceAwayStart[];
extern const u32 gFxLeafRing3SwirlUpStart[];
extern const u32 gFxCrownDropStart[];
extern const u32 gFxSmallStarRing8HopStart[];
extern const u32 gFxSmokeCircle6SpreadStart[];
extern const u32 gFxFlameHopGrowStart[];
extern const u32 gFxFlameFlyGrowStart[];
extern const u32 gFxSunburstFlatGrowStart[];
extern const u32 gFxBatRing12SwirlUpStart[];
extern const u32 gFxBatRing3SwirlUp1Start[];
extern const u32 gFxBatRing3SwirlUp2Start[];
extern const u32 gFxBatRing3SwirlUp3Start[];
extern const u32 gFxBatRing3SwirlUpFastStart[];
extern const u32 gFxFlamePairOrbit16Start[];
extern const u32 gFxFlamePairOrbit32Start[];
extern const u32 gFxFlamePairOrbit48Start[];
extern const u32 gFxFlamePairOrbit64Start[];
extern const u32 gFxFlamePairOrbit80Start[];
extern const u32 gFxSmallStarCircle10SpreadStart[];
extern const u32 gFxSmallStarCircle8ImplodeStart[];
extern const u32 gFxSmallStarRing10SpreadStart[];
extern const u32 gFxSmallStarRing8PulseStart[];
extern const u32 gFxSmallStarRing8ImplodeStart[];
extern const u32 gFxLeafFlutterStart[];
extern const u32 gFxWandBounceAwayStart[];
extern const u32 gFxBubbleRiseLargeStart[];
extern const u32 gFxBubbleRiseMediumStart[];
extern const u32 gFxBubbleRiseSmallStart[];
extern const u32 gFxBubbleSpoutMediumStart[];
extern const u32 gFxBubbleSpoutSmallStart[];
extern const u32 gFxWingFallRightStart[];
extern const u32 gFxWingFallLeftStart[];
extern const u32 gFxBubbleDropLargeStart[];
extern const u32 gFxBubbleDropMediumStart[];
extern const u32 gFxBubbleDropSmallStart[];
extern const u32 gFxPinkOrbBurstStart[];
extern const u32 gFxPinkOrbChargeStart[];
extern const u32 gFxBubbleSpoutLargeStart[];
extern const u32 gFxSmallStarRing5SpinSlantedStart[];
extern const u32 gFxSmallStarRing5SpinSideStart[];
extern const u32 gFxSmallStarRing5SpinUprightStart[];
extern const u32 gFxSmallStarHoop5SpinStart[];
extern const u32 gFxLeafSwingStart[];
extern const u32 gFxSmokeCircle8SpreadStart[];
extern const u32 gFxDustCircle8SpreadStart[];
extern const u32 gFxSmallStarCircle4SpreadStart[];
extern const u32 gFxSmokeCircle4SpreadStart[];
extern const u32 gFxDustCircle4SpreadStart[];
extern const u32 gFxHammerBounceAwayStart[];
extern const u32 gFxGoldHammerBounceAwayStart[];
extern const u32 gFxClubBounceAwayStart[];
extern const u32 gFxRedOhoJeeBounceStart[];
extern const u32 gFxBlueOhoJeeBounceStart[];
extern const u32 gFxFlameSinkGrowStart[];
extern const u32 gFxDarkSmokeDriftRightStart[];
extern const u32 gFxFlameDriftShrinkStart[];
extern const u32 gFxSmallStarDriftSpinStart[];
extern const u32 gFxBeanieSuckedInStart[];
extern const u32 gFxHeartRiseStart[];
extern const u32 gFxGoombaKnockedOffStart[];
extern const u32 gFxSpinyKnockedOffStart[];
extern const u32 gFxBeanieKnockedUpStart[];
extern const u32 gFxStarClusterSpinStart[];
extern const u32 gFxFireballFlyUp1Start[];
extern const u32 gFxFireballFlyUp2Start[];
extern const u32 gFxPurpleFireballFlyUpStart[];
extern const u32 gFxWhiteSpeckRing5SpinUpStart[];
extern const u32 gFxSpeckRing5ConvergeStart[];
extern const u32 gFxBrownSpeckRing5ConvergeStart[];
extern const u32 gFxBigStarCircle6SpinFastStart[];
extern const u32 gFxBigStarCircle6SpinSlowStart[];
extern const u32 gFxSmokePairSpreadFarStart[];
extern const u32 gFxDustPairSpreadFarStart[];
extern const u32 gFxSmallStarPairSpiralUpStart[];
extern const u32 gFxSmallFlameBall10TumbleStart[];
extern const u32 gFxFlameBall8TumbleStart[];
extern const u32 gFxFlameBall8TumbleLargeStart[];
extern const u32 gFxSmallStarBall8TumbleStart[];
extern const u32 gFxLeafRing3SpiralUpStart[];
extern const u32 gFxFireBurstGrowStart[];

/* Each of these starts one point model at (x, y, z), see fx_obj_spawn. */
void spawn_fx_smoke_circle6_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_circle6_spread, 0x4159, 1, 0, 6, mirrored, 0,
                 gFxSmokeCircle6SpreadStart, 2);
}

void spawn_fx_crown_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x97, fx_crown_bounce_away, 0x403F, 0, 0, 1, mirrored, mirrored,
                 gFxCrownBounceAwayStart, 6);
}

void spawn_fx_crown_drop(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, fx_crown_drop, 0x403F, 0, 0, 1, mirrored, mirrored, gFxCrownDropStart, 2);
}

void spawn_fx_light_ball_3(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_light_ball_3, 0x417A, 0, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_fx_light_ball_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_light_ball_2, 0x4179, 0, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_fx_light_ball_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_light_ball_1, 0x4178, 0, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_fx_light_ball_half_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_light_ball_half_2, 0x4179, 0, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_fx_light_ball_half_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_light_ball_half_1, 0x4178, 0, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_fx_sunburst_flat_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 9, fx_sunburst_flat_grow, 0x416B, 1, 0, 1, mirrored, mirrored,
                 gFxSunburstFlatGrowStart, 1);
}

void spawn_fx_mace_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x65, fx_mace_bounce_away, 0x4043, 0, 0, 1, mirrored, mirrored,
                 gFxMaceBounceAwayStart, 6);
}

void spawn_fx_spiny_knocked_off(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x79, fx_spiny_knocked_off, 0x400B, 1, 0, 1, mirrored, mirrored,
                 gFxSpinyKnockedOffStart, 4);
}

void spawn_fx_goomba_knocked_off(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x79, fx_goomba_knocked_off, 0x4002, 1, 0, 1, mirrored, mirrored,
                 gFxGoombaKnockedOffStart, 4);
}

void spawn_fx_white_speck_ring5_spin_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x21, fx_white_speck_ring5_spin_up, 0x4177, 0, 0, 5, mirrored, mirrored,
                 gFxWhiteSpeckRing5SpinUpStart, 5);
}

void spawn_fx_fire_burst_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, fx_fire_burst_grow, 0x4040, 0, 0, 1, mirrored, mirrored,
                 gFxFireBurstGrowStart, 2);
}

void spawn_fx_brown_speck_ring5_converge(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x21, fx_brown_speck_ring5_converge, 0x4176, 0, 0, 5, mirrored, mirrored,
                 gFxBrownSpeckRing5ConvergeStart, 5);
}

void spawn_fx_big_star_circle6_spin_slow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, fx_big_star_circle6_spin_slow, 0x4167, 0, 0, 6, mirrored, mirrored,
                 gFxBigStarCircle6SpinSlowStart, 4);
}

void spawn_fx_big_star_circle6_spin_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x19, fx_big_star_circle6_spin_fast, 0x4167, 0, 0, 6, mirrored, mirrored,
                 gFxBigStarCircle6SpinFastStart, 4);
}

void spawn_fx_star_cluster_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x45, fx_star_cluster_spin, 0x4168, 0, 0, 1, mirrored, mirrored,
                 gFxStarClusterSpinStart, 4);
}

void spawn_fx_small_star_drift_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, fx_small_star_drift_spin, 0x4165, 0, 0, 1, mirrored, 0,
                 gFxSmallStarDriftSpinStart, 7);
}

void spawn_fx_flame_sink_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x14, fx_flame_sink_grow, 0x415F, 1, 0, 1, mirrored, 0, gFxFlameSinkGrowStart, 5);
}

void spawn_fx_dust_pair_spread_far(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_pair_spread_far, 0x415B, 0, 0, 2, mirrored, 0, gFxDustPairSpreadFarStart,
                 2);
}

void spawn_fx_smoke_pair_spread_far(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_pair_spread_far, 0x4159, 0, 0, 2, mirrored, 0,
                 gFxSmokePairSpreadFarStart, 2);
}

void spawn_fx_dark_smoke_drift_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dark_smoke_drift_right, 0x415A, 0, 0, 1, mirrored, 0,
                 gFxDarkSmokeDriftRightStart, 4);
}

void spawn_fx_flame_drift_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x11, fx_flame_drift_shrink, 0x415F, 1, 0, 1, mirrored, 0, gFxFlameDriftShrinkStart,
                 5);
}

void spawn_fx_beanie_knocked_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x29, fx_beanie_knocked_up, 0x40B0, 1, 0, 1, mirrored, mirrored,
                 gFxBeanieKnockedUpStart, 5);
}

void spawn_fx_blue_oho_jee_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x3D, fx_blue_oho_jee_bounce, 0x40C8, 8, 0, 1, mirrored, mirrored,
                 gFxBlueOhoJeeBounceStart, 6);
}

void spawn_fx_red_oho_jee_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x3D, fx_red_oho_jee_bounce, 0x40C6, 8, 0, 1, mirrored, mirrored,
                 gFxRedOhoJeeBounceStart, 6);
}

void spawn_fx_purple_fireball_fly_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 9, fx_purple_fireball_fly_up, 0x40E1, 1, 0, 5, mirrored, mirrored,
                 gFxPurpleFireballFlyUpStart, 2);
}

void spawn_fx_fireball_fly_up_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 9, fx_fireball_fly_up_2, 0x40E0, 1, 0, 5, mirrored, mirrored,
                 gFxFireballFlyUp2Start, 2);
}

void spawn_fx_fireball_fly_up_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 9, fx_fireball_fly_up_1, 0x40E6, 1, 0, 5, mirrored, mirrored,
                 gFxFireballFlyUp1Start, 2);
}

void spawn_fx_speck_ring5_converge(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, fx_speck_ring5_converge, 0x4175, 0, 0, 5, mirrored, mirrored,
                 gFxSpeckRing5ConvergeStart, 5);
}

void spawn_fx_beanie_sucked_in(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, fx_beanie_sucked_in, 0x40AA, 0x2E, 0, 1, mirrored, mirrored,
                 gFxBeanieSuckedInStart, 6);
}

void spawn_fx_gold_hammer_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x65, fx_gold_hammer_bounce_away, 0x40AD, 0, 0, 1, mirrored, mirrored,
                 gFxGoldHammerBounceAwayStart, 6);
}

void spawn_fx_hammer_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x65, fx_hammer_bounce_away, 0x40AC, 0, 0, 1, mirrored, mirrored,
                 gFxHammerBounceAwayStart, 6);
}

void spawn_fx_club_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x65, fx_club_bounce_away, 0x40AF, 0, 0, 1, mirrored, mirrored,
                 gFxClubBounceAwayStart, 6);
}

void spawn_fx_heart_rise(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1F, fx_heart_rise, 0x40F4, 0, 0, 1, mirrored, 0, gFxHeartRiseStart, 2);
}

void spawn_fx_bubble_spout_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, fx_bubble_spout_small, 0x4183, 0, 0, 1, mirrored, 0, gFxBubbleSpoutSmallStart,
                 2);
}

void spawn_fx_bubble_spout_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, fx_bubble_spout_medium, 0x4183, 0, 0, 1, mirrored, 0,
                 gFxBubbleSpoutMediumStart, 2);
}

void spawn_fx_bubble_spout_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, fx_bubble_spout_large, 0x4183, 0, 0, 1, mirrored, 0, gFxBubbleSpoutLargeStart,
                 2);
}

void spawn_fx_wing_fall_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x33, fx_wing_fall_left, 0x4079, 0, 0, 1, mirrored, mirrored, gFxWingFallLeftStart,
                 5);
}

void spawn_fx_wing_fall_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x33, fx_wing_fall_right, 0x4079, 0, 0, 1, mirrored, mirrored,
                 gFxWingFallRightStart, 5);
}

void spawn_fx_wand_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x65, fx_wand_bounce_away, 0x4110, 0, 0, 1, mirrored, mirrored,
                 gFxWandBounceAwayStart, 6);
}

void spawn_fx_small_star_hoop5_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, fx_small_star_hoop5_spin, 0x4165, 0, 0, 5, mirrored, mirrored,
                 gFxSmallStarHoop5SpinStart, 5);
}

void spawn_fx_small_star_ring5_spin_upright(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, fx_small_star_ring5_spin_upright, 0x4165, 0, 0, 5, mirrored, mirrored,
                 gFxSmallStarRing5SpinUprightStart, 5);
}

void spawn_fx_small_star_ring5_spin_slanted(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, fx_small_star_ring5_spin_slanted, 0x4165, 0, 0, 5, mirrored, mirrored,
                 gFxSmallStarRing5SpinSlantedStart, 5);
}

void spawn_fx_small_star_ring5_spin_side(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, fx_small_star_ring5_spin_side, 0x4165, 0, 0, 5, mirrored, mirrored,
                 gFxSmallStarRing5SpinSideStart, 5);
}

void spawn_fx_leaf_swing(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x51, fx_leaf_swing, 0x416C, 0, 0, 1, mirrored, mirrored, gFxLeafSwingStart, 4);
}

void spawn_fx_leaf_flutter(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x51, fx_leaf_flutter, 0x416C, 1, 0, 1, mirrored, mirrored, gFxLeafFlutterStart, 4);
}

void spawn_fx_dust_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_circle4_spread, 0x415B, 1, 0, 4, mirrored, 0, gFxDustCircle4SpreadStart,
                 2);
}

void spawn_fx_dust_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_circle8_spread, 0x415B, 1, 0, 8, mirrored, 0, gFxDustCircle8SpreadStart,
                 2);
}

void spawn_fx_smoke_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_circle4_spread, 0x4159, 1, 0, 4, mirrored, 0,
                 gFxSmokeCircle4SpreadStart, 2);
}

void spawn_fx_smoke_circle8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_circle8_spread, 0x4159, 1, 0, 8, mirrored, 0,
                 gFxSmokeCircle8SpreadStart, 2);
}

void spawn_fx_bubble_drop_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x29, fx_bubble_drop_small, 0x4183, 0, 0, 1, mirrored, mirrored,
                 gFxBubbleDropSmallStart, 2);
}

void spawn_fx_bubble_drop_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x24, fx_bubble_drop_medium, 0x4183, 0, 0, 1, mirrored, mirrored,
                 gFxBubbleDropMediumStart, 2);
}

void spawn_fx_bubble_drop_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x20, fx_bubble_drop_large, 0x4183, 0, 0, 1, mirrored, mirrored,
                 gFxBubbleDropLargeStart, 2);
}

void spawn_fx_bubble_rise_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, fx_bubble_rise_small, 0x4183, 0, 0, 1, mirrored, 0, gFxBubbleRiseSmallStart,
                 2);
}

void spawn_fx_bubble_rise_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, fx_bubble_rise_medium, 0x4183, 0, 0, 1, mirrored, 0, gFxBubbleRiseMediumStart,
                 2);
}

void spawn_fx_bubble_rise_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, fx_bubble_rise_large, 0x4183, 0, 0, 1, mirrored, 0, gFxBubbleRiseLargeStart,
                 2);
}

void spawn_fx_small_star_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, fx_small_star_circle4_spread, 0x4165, 0, 0, 4, mirrored, mirrored,
                 gFxSmallStarCircle4SpreadStart, 2);
}

void spawn_fx_pink_orb_burst(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 5, fx_pink_orb_burst, 0x40D3, 0, 0, 1, mirrored, mirrored, gFxPinkOrbBurstStart, 1);
}

void spawn_fx_pink_orb_charge(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x8D, fx_pink_orb_charge, 0x40D3, 1, 0, 1, mirrored, mirrored,
                 gFxPinkOrbChargeStart, 2);
}

void spawn_fx_bat_ring12_swirl_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, fx_bat_ring12_swirl_up, 0x40C4, 0, 0, 0xC, mirrored, mirrored,
                 gFxBatRing12SwirlUpStart, 4);
}

void spawn_fx_bat_ring3_swirl_up_3(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, fx_bat_ring3_swirl_up_3, 0x40C4, 0, 0, 3, mirrored, mirrored,
                 gFxBatRing3SwirlUp3Start, 4);
}

void spawn_fx_bat_ring3_swirl_up_2(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, fx_bat_ring3_swirl_up_2, 0x40C4, 0, 0, 3, mirrored, mirrored,
                 gFxBatRing3SwirlUp2Start, 4);
}

void spawn_fx_bat_ring3_swirl_up_1(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, fx_bat_ring3_swirl_up_1, 0x40C4, 0, 0, 3, mirrored, mirrored,
                 gFxBatRing3SwirlUp1Start, 4);
}

void spawn_fx_bat_ring3_swirl_up_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, fx_bat_ring3_swirl_up_fast, 0x40C4, 0, 0, 3, mirrored, mirrored,
                 gFxBatRing3SwirlUpFastStart, 4);
}

void spawn_fx_coin_toss_bounce_short(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x29, fx_coin_toss_bounce_short, 0x416D, 0, 0, 1, mirrored, mirrored,
                 gFxCoinTossBounceShortStart, 3);
}

void spawn_fx_coin_spray10_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x97, fx_coin_spray10_bounce, 0x416D, 0, 0, 0xA, mirrored, mirrored,
                 gFxCoinSpray10BounceStart, 5);
}

void spawn_fx_coin_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x83, fx_coin_bounce_away, 0x416D, 0, 0, 1, mirrored, mirrored,
                 gFxCoinBounceAwayStart, 5);
}

void spawn_fx_blue_coin_bounce_away(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x83, fx_blue_coin_bounce_away, 0x416E, 0, 0, 1, mirrored, mirrored,
                 gFxBlueCoinBounceAwayStart, 5);
}

void spawn_fx_coin_toss_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x97, fx_coin_toss_bounce, 0x416D, 0, 0, 1, mirrored, mirrored,
                 gFxCoinTossBounceStart, 3);
}

void spawn_fx_coin_drop_bounce(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x97, fx_coin_drop_bounce, 0x416D, 0, 0, 1, mirrored, mirrored,
                 gFxCoinDropBounceStart, 3);
}

void spawn_fx_leaf_ring3_swirl_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, fx_leaf_ring3_swirl_up, 0x416C, 0, 0, 3, mirrored, mirrored,
                 gFxLeafRing3SwirlUpStart, 4);
}

void spawn_fx_leaf_ring3_spiral_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xB5, fx_leaf_ring3_spiral_up, 0x416C, 0, 0, 3, mirrored, mirrored,
                 gFxLeafRing3SpiralUpStart, 3);
}

void spawn_fx_flame_hop_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x43, fx_flame_hop_grow, 0x415F, 0, 0, 1, mirrored, mirrored, gFxFlameHopGrowStart,
                 4);
}

void spawn_fx_flame_fly_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x25, fx_flame_fly_grow, 0x415F, 0, 0, 1, mirrored, mirrored, gFxFlameFlyGrowStart,
                 2);
}

void spawn_fx_flame_pair_orbit_80(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xA1, fx_flame_pair_orbit_80, 0x415F, 0, 0, 2, mirrored, mirrored,
                 gFxFlamePairOrbit80Start, 3);
}

void spawn_fx_flame_pair_orbit_64(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xA1, fx_flame_pair_orbit_64, 0x415F, 0, 0, 2, mirrored, mirrored,
                 gFxFlamePairOrbit64Start, 3);
}

void spawn_fx_flame_pair_orbit_48(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xA1, fx_flame_pair_orbit_48, 0x415F, 0, 0, 2, mirrored, mirrored,
                 gFxFlamePairOrbit48Start, 3);
}

void spawn_fx_flame_pair_orbit_32(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xA1, fx_flame_pair_orbit_32, 0x415F, 0, 0, 2, mirrored, mirrored,
                 gFxFlamePairOrbit32Start, 3);
}

void spawn_fx_flame_pair_orbit_16(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xA1, fx_flame_pair_orbit_16, 0x415F, 0, 0, 2, mirrored, mirrored,
                 gFxFlamePairOrbit16Start, 3);
}

void spawn_fx_small_star_ball8_tumble(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF1, fx_small_star_ball8_tumble, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gFxSmallStarBall8TumbleStart, 1);
}

void spawn_fx_flame_ball8_tumble_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF1, fx_flame_ball8_tumble_large, 0x415F, 0, 0, 8, mirrored, mirrored,
                 gFxFlameBall8TumbleLargeStart, 1);
}

void spawn_fx_flame_ball8_tumble(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF1, fx_flame_ball8_tumble, 0x415F, 0, 0, 8, mirrored, mirrored,
                 gFxFlameBall8TumbleStart, 1);
}

void spawn_fx_small_flame_ball10_tumble(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF1, fx_small_flame_ball10_tumble, 0x415E, 0, 0, 0xA, mirrored, mirrored,
                 gFxSmallFlameBall10TumbleStart, 1);
}

void spawn_fx_small_star_pair_spiral_up(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x3D, fx_small_star_pair_spiral_up, 0x4165, 0, 0, 2, mirrored, mirrored,
                 gFxSmallStarPairSpiralUpStart, 2);
}

void spawn_fx_small_star_ring8_hop(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x29, fx_small_star_ring8_hop, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gFxSmallStarRing8HopStart, 5);
}

void spawn_fx_small_star_ring8_implode(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x79, fx_small_star_ring8_implode, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gFxSmallStarRing8ImplodeStart, 3);
}

void spawn_fx_small_star_circle8_implode(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x79, fx_small_star_circle8_implode, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gFxSmallStarCircle8ImplodeStart, 3);
}

void spawn_fx_small_star_ring10_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1F, fx_small_star_ring10_spread, 0x4165, 0, 0, 0xA, mirrored, mirrored,
                 gFxSmallStarRing10SpreadStart, 2);
}

void spawn_fx_small_star_circle10_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1F, fx_small_star_circle10_spread, 0x4165, 0, 0, 0xA, mirrored, mirrored,
                 gFxSmallStarCircle10SpreadStart, 2);
}

void spawn_fx_small_star_ring8_pulse(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, fx_small_star_ring8_pulse, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gFxSmallStarRing8PulseStart, 3);
}

void spawn_fx_small_star_circle8_pulse(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, fx_small_star_circle8_pulse, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gFxSmallStarCircle8PulseStart, 3);
}

void spawn_fx_small_star_circle8_gather(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1F, fx_small_star_circle8_gather, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gFxSmallStarCircle8GatherStart, 3);
}

void spawn_fx_small_star_ring6_hop(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, fx_small_star_ring6_hop, 0x4165, 0, 0, 6, mirrored, mirrored,
                 gFxSmallStarRing6HopStart, 5);
}

void spawn_fx_smoke_ring8_swirl_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_ring8_swirl_large, 0x4159, 0, 0, 8, mirrored, mirrored,
                 gFxSmokeRing8SwirlLargeStart, 3);
}

void spawn_fx_smoke_ring8_swirl_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_ring8_swirl_medium, 0x4159, 0, 0, 8, mirrored, mirrored,
                 gFxSmokeRing8SwirlMediumStart, 3);
}

void spawn_fx_smoke_ring8_swirl_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_ring8_swirl_small, 0x4159, 0, 0, 8, mirrored, mirrored,
                 gFxSmokeRing8SwirlSmallStart, 3);
}

void spawn_fx_sandoon_turn_back(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x11, fx_sandoon_turn_back, 0x4184, 1, 0, 1, mirrored, mirrored,
                 gFxSandoonTurnBackStart, 2);
}

void spawn_fx_sandoon_land(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xC, fx_sandoon_land, 0x4184, 0, 0, 1, mirrored, mirrored, gFxSandoonLandStart, 2);
}

void spawn_fx_sandoon_jump_turned(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xC, fx_sandoon_jump_turned, 0x4184, 1, 0, 1, mirrored, mirrored,
                 gFxSandoonJumpTurnedStart, 2);
}

void spawn_fx_sandoon_turn_over(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x11, fx_sandoon_turn_over, 0x4184, 0, 0, 1, mirrored, mirrored,
                 gFxSandoonTurnOverStart, 2);
}

void spawn_fx_sandoon_land_turned(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xC, fx_sandoon_land_turned, 0x4184, 1, 0, 1, mirrored, mirrored,
                 gFxSandoonLandTurnedStart, 2);
}

// Spawns a point-model object. Parameters 5 to 13 are passed on the stack as one block:
// callback, attribute, mode, a zero word, point count, two flag words, start data, count.

extern const u32 gFxDustDriftLeftStart[];
extern const u32 gFxDustDriftRightStart[];
extern const u32 gFxSmokeDriftLeftStart[];
extern const u32 gFxSmokeDriftRightStart[];
extern const u32 gFxDustSlideLeftStart[];
extern const u32 gFxSpeckCircle8GatherStart[];
extern const u32 gFxSmallStarSpray5Start[];
extern const u32 gFxGreenSplinterSpray9Start[];
extern const u32 gFxPurpleSplinterSpray9Start[];
extern const u32 gFxDustRing4SpreadStart[];
extern const u32 gFxSmokeRing4SpreadStart[];
extern const u32 gFxDustRing8SpreadStart[];
extern const u32 gFxSmokeSinkLeftStart[];
extern const u32 gFxSmokeSinkRightStart[];
extern const u32 gFxSandoonJumpStart[];
extern const u32 gFxWigglerWalkStart[];
extern const u32 gFxDustRing12BurstStart[];
extern const u32 gFxGlintShrinkStart[];
extern const u32 gFxDustRing12SpreadStart[];
extern const u32 gFxPinkSmokeRing4SpreadStart[];
extern const u32 gFxSunburstShrinkStart[];
extern const u32 gFxSmokeHoldStart[];
extern const u32 gFxSpeckRing4GatherStart[];
extern const u32 gFxSpeckSpray5Start[];
extern const u32 gFxDustHoop8SpreadFastStart[];
extern const u32 gFxDustHoop8SpreadStart[];
extern const u32 gFxSmokeHoop8DriftSmallStart[];
extern const u32 gFxPurpleRockSpray10Start[];
extern const u32 gFxBigStarRing5SpreadStart[];
extern const u32 gFxPurpleRockSpray6Start[];
extern const u32 gFxSmallStarRing5SpinStart[];
extern const u32 gFxSmallStarRing6SpinNearStart[];
extern const u32 gFxSmallStarRing6SpinMidStart[];
extern const u32 gFxSmallStarRing6SpinFarStart[];
extern const u32 gFxSmallStarRing6SpinFarthestStart[];
extern const u32 gFxOrbRing4SinkRightStart[];
extern const u32 gFxOrbRing4RiseLeftStart[];
extern const u32 gFxOrbRing4RiseStart[];
extern const u32 gFxOrbRing4TurnStart[];
extern const u32 gFxRockRing4BounceHighStart[];
extern const u32 gFxRockRing4BounceLowStart[];
extern const u32 gFxSmokeHoop8DriftLargeStart[];
extern const u32 gFxSmokeHoop8DriftMediumStart[];
extern const u32 gFxHotRockSpray5HighStart[];
extern const u32 gFxHotRockSpray5LowStart[];
extern const u32 gFxWhiteDiscGrowStart[];
extern const u32 gFxSmokeTrailSmallStart[];
extern const u32 gFxSmokeTrailLargeStart[];
extern const u32 gFxSandBallGrowStart[];
extern const u32 gFxHotRockSpray5Start[];
extern const u32 gFxSmokeCircle8HighFastStart[];
extern const u32 gFxDarkSmokeCircle8HighStart[];
extern const u32 gFxSmokeCircle8HighStart[];
extern const u32 gFxDustRing8SpreadLargeStart[];
extern const u32 gFxSmokeCircle8HighSlowStart[];
extern const u32 gFxSmokeCircle8HighSmallStart[];
extern const u32 gFxSpeckHoop8SpreadShortStart[];
extern const u32 gFxSpeckHoop8SpreadMediumStart[];
extern const u32 gFxSpeckHoop8SpreadLongStart[];
extern const u32 gFxSmokePairSpreadStart[];
extern const u32 gFxSmokePairSpreadWideStart[];
extern const u32 gFxSmokePairSpreadWiderStart[];
extern const u32 gFxSmokePairSpreadSmallStart[];

/* Each of these starts one point model at (x, y, z), see fx_obj_spawn. */
void spawn_fx_sandoon_jump(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xC, fx_sandoon_jump, 0x4184, 0, 0, 1, mirrored, mirrored, gFxSandoonJumpStart, 2);
}

void spawn_fx_sand_ball_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x41, fx_sand_ball_grow, 0x40DC, 0, 0, 1, mirrored, mirrored, gFxSandBallGrowStart,
                 1);
}

void spawn_fx_glint_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 9, fx_glint_shrink, 0x4182, 0, 0, 1, mirrored, mirrored, gFxGlintShrinkStart, 1);
}

void spawn_fx_wiggler_walk(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x79, fx_wiggler_walk, 0x400C, 5, 0, 1, mirrored, mirrored, gFxWigglerWalkStart, 2);
}

void spawn_fx_pink_smoke_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_pink_smoke_ring4_spread, 0x415C, 5, 0, 4, mirrored, 0,
                 gFxPinkSmokeRing4SpreadStart, 3);
}

void spawn_fx_small_star_spray5(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, fx_small_star_spray5, 0x4165, 0, 0, 5, mirrored, mirrored,
                 gFxSmallStarSpray5Start, 6);
}

void spawn_fx_smoke_sink_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_sink_right, 0x4159, 5, 0, 1, 0, 0, gFxSmokeSinkRightStart, 4);
}

void spawn_fx_smoke_sink_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_sink_left, 0x4159, 5, 0, 1, 0, 0, gFxSmokeSinkLeftStart, 4);
}

void spawn_fx_dust_ring12_burst(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_ring12_burst, 0x415B, 0, 0, 0xC, mirrored, 0, gFxDustRing12BurstStart,
                 2);
}

void spawn_fx_dust_ring12_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_ring12_spread, 0x415B, 1, 0, 0xC, mirrored, 0, gFxDustRing12SpreadStart,
                 2);
}

void spawn_fx_dust_ring8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_ring8_spread, 0x415B, 0, 0, 8, mirrored, 0, gFxDustRing8SpreadStart, 3);
}

void spawn_fx_smoke_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_ring4_spread, 0x4159, 0, 0, 4, mirrored, 0, gFxSmokeRing4SpreadStart,
                 3);
}

void spawn_fx_dust_ring4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_ring4_spread, 0x415B, 0, 0, 4, mirrored, 0, gFxDustRing4SpreadStart, 3);
}

void spawn_fx_purple_splinter_spray9(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, fx_purple_splinter_spray9, 0x417D, 0, 0, 9, mirrored, mirrored,
                 gFxPurpleSplinterSpray9Start, 6);
}

void spawn_fx_green_splinter_spray9(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, fx_green_splinter_spray9, 0x417C, 0, 0, 9, mirrored, mirrored,
                 gFxGreenSplinterSpray9Start, 6);
}

void spawn_fx_speck_circle8_gather(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, fx_speck_circle8_gather, 0x4175, 0, 0, 8, 0, mirrored,
                 gFxSpeckCircle8GatherStart, 3);
}

void spawn_fx_dust_hold_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_hold_high, 0x415B, 5, 0, 1, mirrored, 0, NULL, 0);
}

void spawn_fx_smoke_hold_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_hold_high, 0x4159, 5, 0, 1, mirrored, 0, NULL, 0);
}

void spawn_fx_dust_ring8_spread_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_ring8_spread_large, 0x415B, 1, 0, 8, mirrored, 0,
                 gFxDustRing8SpreadLargeStart, 3);
}

void spawn_fx_speck_ring4_gather(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x17, fx_speck_ring4_gather, 0x4175, 0, 0, 4, 0, mirrored, gFxSpeckRing4GatherStart,
                 4);
}

void spawn_fx_hot_rock_spray5_low(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, fx_hot_rock_spray5_low, 0x4172, 3, 0, 5, mirrored, mirrored,
                 gFxHotRockSpray5LowStart, 6);
}

void spawn_fx_hot_rock_spray5_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, fx_hot_rock_spray5_high, 0x4172, 3, 0, 5, mirrored, mirrored,
                 gFxHotRockSpray5HighStart, 6);
}

void spawn_fx_smoke_hold(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_hold, 0x4159, 4, 0, 1, mirrored, 0, gFxSmokeHoldStart, 1);
}

void spawn_fx_dust_slide_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_slide_left, 0x415B, 0, 0, 1, mirrored, 0, gFxDustSlideLeftStart, 2);
}

void spawn_fx_smoke_drift_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_drift_right, 0x4159, 0, 0, 1, mirrored, 0, gFxSmokeDriftRightStart, 4);
}

void spawn_fx_smoke_drift_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_drift_left, 0x4159, 0, 0, 1, mirrored, 0, gFxSmokeDriftLeftStart, 4);
}

void spawn_fx_dust_drift_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_drift_right, 0x415B, 0, 0, 1, mirrored, 0, gFxDustDriftRightStart, 4);
}

void spawn_fx_dust_drift_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_drift_left, 0x415B, 0, 0, 1, mirrored, 0, gFxDustDriftLeftStart, 4);
}

void spawn_fx_smoke_trail_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_trail_large, 0x4159, 1, 0, 1, mirrored, 0, gFxSmokeTrailLargeStart, 1);
}

void spawn_fx_smoke_trail_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_trail_small, 0x4159, 1, 0, 1, mirrored, 0, gFxSmokeTrailSmallStart, 1);
}

void spawn_fx_sunburst_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xC, fx_sunburst_shrink, 0x416B, 0, 0, 1, mirrored, mirrored,
                 gFxSunburstShrinkStart, 1);
}

void spawn_fx_white_disc_flash(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 3, fx_white_disc_flash, 0x416A, 0, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_fx_smoke_circle8_high_slow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_circle8_high_slow, 0x4159, 1, 0, 8, mirrored, 0,
                 gFxSmokeCircle8HighSlowStart, 2);
}

void spawn_fx_smoke_circle8_high_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_circle8_high_small, 0x4159, 1, 0, 8, mirrored, 0,
                 gFxSmokeCircle8HighSmallStart, 2);
}

void spawn_fx_smoke_circle8_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_circle8_high, 0x4159, 1, 0, 8, mirrored, 0, gFxSmokeCircle8HighStart,
                 2);
}

void spawn_fx_dark_smoke_circle8_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dark_smoke_circle8_high, 0x415A, 1, 0, 8, mirrored, 0,
                 gFxDarkSmokeCircle8HighStart, 2);
}

void spawn_fx_smoke_circle8_high_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_circle8_high_fast, 0x4159, 1, 0, 8, mirrored, 0,
                 gFxSmokeCircle8HighFastStart, 2);
}

void spawn_fx_smoke_pair_spread_wider(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_pair_spread_wider, 0x4159, 0, 0, 2, mirrored, mirrored,
                 gFxSmokePairSpreadWiderStart, 2);
}

void spawn_fx_smoke_pair_spread_wide(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_pair_spread_wide, 0x4159, 0, 0, 2, mirrored, mirrored,
                 gFxSmokePairSpreadWideStart, 2);
}

void spawn_fx_smoke_pair_spread_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_pair_spread_small, 0x4159, 0, 0, 2, mirrored, 0,
                 gFxSmokePairSpreadSmallStart, 2);
}

void spawn_fx_smoke_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_pair_spread, 0x4159, 0, 0, 2, mirrored, 0, gFxSmokePairSpreadStart, 2);
}

void spawn_fx_speck_hoop8_spread_long(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, fx_speck_hoop8_spread_long, 0x4175, 0, 0, 8, mirrored, mirrored,
                 gFxSpeckHoop8SpreadLongStart, 2);
}

void spawn_fx_speck_hoop8_spread_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, fx_speck_hoop8_spread_medium, 0x4175, 0, 0, 8, mirrored, mirrored,
                 gFxSpeckHoop8SpreadMediumStart, 2);
}

void spawn_fx_speck_hoop8_spread_short(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x11, fx_speck_hoop8_spread_short, 0x4175, 0, 0, 8, mirrored, mirrored,
                 gFxSpeckHoop8SpreadShortStart, 2);
}

void spawn_fx_hot_rock_spray5(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, fx_hot_rock_spray5, 0x4172, 3, 0, 5, mirrored, mirrored,
                 gFxHotRockSpray5Start, 6);
}

void spawn_fx_speck_spray5(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, fx_speck_spray5, 0x4175, 0, 0, 5, mirrored, mirrored, gFxSpeckSpray5Start, 4);
}

void spawn_fx_dust_hoop8_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_hoop8_spread, 0x415B, 0, 0, 8, mirrored, 0, gFxDustHoop8SpreadStart, 3);
}

void spawn_fx_dust_hoop8_spread_fast(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_hoop8_spread_fast, 0x415B, 4, 0, 8, mirrored, 0,
                 gFxDustHoop8SpreadFastStart, 3);
}

void spawn_fx_dust_hold(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_dust_hold, 0x415B, 5, 0, 1, mirrored, 0, NULL, 0);
}

void spawn_fx_smoke_hoop8_drift_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_hoop8_drift_small, 0x4159, 0, 0, 8, mirrored, 0,
                 gFxSmokeHoop8DriftSmallStart, 3);
}

void spawn_fx_smoke_hoop8_drift_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_hoop8_drift_medium, 0x4159, 0, 0, 8, mirrored, 0,
                 gFxSmokeHoop8DriftMediumStart, 3);
}

void spawn_fx_smoke_hoop8_drift_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_smoke_hoop8_drift_large, 0x4159, 0, 0, 8, mirrored, 0,
                 gFxSmokeHoop8DriftLargeStart, 3);
}

void spawn_fx_orb_ring4_rise_left(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_orb_ring4_rise_left, 0x4174, 0, 0, 4, 0, mirrored, gFxOrbRing4RiseLeftStart,
                 3);
}

void spawn_fx_orb_ring4_sink_right(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_orb_ring4_sink_right, 0x4174, 0, 0, 4, 0, mirrored,
                 gFxOrbRing4SinkRightStart, 3);
}

void spawn_fx_orb_ring4_turn(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, fx_orb_ring4_turn, 0x4174, 0, 0, 4, 0, mirrored, gFxOrbRing4TurnStart, 2);
}

void spawn_fx_orb_ring4_rise(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, fx_orb_ring4_rise, 0x4174, 0, 0, 4, 0, mirrored, gFxOrbRing4RiseStart, 2);
}

void spawn_fx_rock_ring4_bounce_low(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_rock_ring4_bounce_low, 0x4173, 4, 0, 4, mirrored, mirrored,
                 gFxRockRing4BounceLowStart, 7);
}

void spawn_fx_rock_ring4_bounce_high(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_rock_ring4_bounce_high, 0x4173, 4, 0, 4, mirrored, mirrored,
                 gFxRockRing4BounceHighStart, 7);
}

void spawn_fx_purple_rock_spray10(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, fx_purple_rock_spray10, 0x4172, 0, 0, 0xA, mirrored, mirrored,
                 gFxPurpleRockSpray10Start, 5);
}

void spawn_fx_purple_rock_spray6(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x10, fx_purple_rock_spray6, 0x4172, 0, 0, 6, mirrored, mirrored,
                 gFxPurpleRockSpray6Start, 6);
}

void spawn_fx_small_star_ring6_spin_farthest(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x25, fx_small_star_ring6_spin_farthest, 0x4165, 0, 0, 6, mirrored, mirrored,
                 gFxSmallStarRing6SpinFarthestStart, 5);
}

void spawn_fx_small_star_ring6_spin_far(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1B, fx_small_star_ring6_spin_far, 0x4165, 0, 0, 6, mirrored, mirrored,
                 gFxSmallStarRing6SpinFarStart, 5);
}

void spawn_fx_small_star_ring6_spin_mid(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1B, fx_small_star_ring6_spin_mid, 0x4165, 0, 0, 6, mirrored, mirrored,
                 gFxSmallStarRing6SpinMidStart, 5);
}

void spawn_fx_small_star_ring6_spin_near(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1B, fx_small_star_ring6_spin_near, 0x4165, 0, 0, 6, mirrored, mirrored,
                 gFxSmallStarRing6SpinNearStart, 5);
}

void spawn_fx_small_star_ring5_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, fx_small_star_ring5_spin, 0x4165, 0, 0, 5, mirrored, mirrored,
                 gFxSmallStarRing5SpinStart, 5);
}

void spawn_fx_big_star_ring5_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, fx_big_star_ring5_spread, 0x4164, 0, 0, 5, mirrored, mirrored,
                 gFxBigStarRing5SpreadStart, 4);
}

void spawn_fx_white_disc_grow(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 5, fx_white_disc_grow, 0x4169, 0, 0, 1, mirrored, mirrored, gFxWhiteDiscGrowStart,
                 1);
}
