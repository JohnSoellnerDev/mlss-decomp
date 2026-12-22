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
void obj_spin_model5(struct PointModel *obj)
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
void obj_fall_point(struct PointModel *obj)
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
 * Effect update, a copy of obj_fall_point for another effect: draws 1 piece that falls. Its y offset grows by
 * the y speed, which grows by 0x40 every frame (gravity); its x offset grows by the x speed. obj->mirrored
 * mirrors it in x, and the sprite's y scale is set to 0xFF00 (flipped). State is 4 words in obj->data (y
 * offset, y speed, x offset, x speed), then 3 words (x, y, z) for the piece.
 */
void obj_fall_point_b(struct PointModel *obj)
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
void obj_bounce_point(struct PointModel *obj)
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
void obj_slide_point(struct PointModel *obj)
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

extern const u32 gSpawnStartGrowPoint1[];
extern const u32 gSpawnStartPulseModel6[];
extern const u32 gSpawnStartTilt45Model4[];
extern const u32 gSpawnStartPulseModel8[];
extern const u32 gSpawnStartSpinModel10[];
extern const u32 gSpawnStartRisePoint[];
extern const u32 gSpawnStartSpinModel6[];

// Places the one point in the object's data (an 8.8 offset, mirrored when the object is flipped) at
// the object's position, through the camera, and draws the sprite at half size (scale 0x80).
void obj_fixed_point(struct PointModel *obj)
{
    u32 *data;
    struct Sprite *sprite;

    data = obj->data;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    sprite->scaleX = 0x80;
    sprite->scaleY = 0x80;
}

// Same code as obj_fixed_point: draws one point at the object's position plus the (x, y, z) offset in
// obj->data (8.8 fixed point, x mirrored when obj->mirrored is set), then sets the sprite's scale
// (scaleX/scaleY) to half size (0x80).
void obj_fixed_point_b(struct PointModel *obj)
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
// the object's position, through the camera. Unlike obj_fixed_point it leaves the sprite's scale alone.
void obj_place_point(struct PointModel *obj)
{
    u32 *data;

    data = obj->data;
    MODEL_DRAW_ONE(obj, obj->sprite, data);
}

// Same code as obj_place_point: draws the one point in the object's data (an 8.8 (x, y, z) offset, x mirrored
// when obj->mirrored is set) at the object's position, through the camera.
void obj_place_point_b(struct PointModel *obj)
{
    u32 *data;

    data = obj->data;
    MODEL_DRAW_ONE(obj, obj->sprite, data);
}

// Same code as obj_place_point: draws the one point in the object's data (an 8.8 (x, y, z) offset, x mirrored
// when obj->mirrored is set) at the object's position, through the camera.
void obj_place_point_c(struct PointModel *obj)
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
void obj_fall_floor_point(struct PointModel *obj)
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
void obj_bounce_point_b(struct PointModel *obj)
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
void obj_pulse_model6_b(struct PointModel *obj)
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
void obj_spin_model6(struct PointModel *obj)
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
void obj_rise_point(struct PointModel *obj)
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
void obj_spin_model10(struct PointModel *obj)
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
void obj_pulse_model8(struct PointModel *obj)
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
void obj_tilt45_model4(struct PointModel *obj)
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
void obj_pulse_model6(struct PointModel *obj)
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
void obj_grow_point1(struct PointModel *obj)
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
void spawn_tbl_6b60(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x20, obj_grow_point1, 0x4027, 0, 0, 1, mirrored, mirrored, gSpawnStartGrowPoint1,
                 2);
}

void spawn_tbl_6b58(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_pulse_model6, 0x415D, 1, 0, 6, mirrored, 0, gSpawnStartPulseModel6, 2);
}

void spawn_tbl_6b50(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt45_model4, 0x415D, 1, 0, 4, mirrored, 0, gSpawnStartTilt45Model4, 2);
}

void spawn_tbl_6b48(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_pulse_model8, 0x415D, 1, 0, 8, mirrored, 0, gSpawnStartPulseModel8, 2);
}

void spawn_tbl_6b3c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_spin_model10, 0x415B, 5, 0, 0xA, mirrored, 0, gSpawnStartSpinModel10, 3);
}

void spawn_tbl_6b34(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x8D, obj_rise_point, 0x402B, 1, 0, 1, mirrored, mirrored, gSpawnStartRisePoint, 2);
}

void spawn_tbl_6b24(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, obj_spin_model6, 0x404D, 0, 0, 6, mirrored, mirrored, gSpawnStartSpinModel6,
                 4);
}

// Spawns a point-model object. Parameters 5 to 13 are passed on the stack as one block:
// callback, attribute, mode, a zero word, point count, two flag words, start data, count.

extern const u32 gPointModelStartFallAccel00cc[];
extern const u32 gPointModelStartFallAccelFd84[];
extern const u32 gPointModelStartFallAccelFfc0[];
extern const u32 gPointModelStartRecXDrift01d8[];
extern const u32 gPointModelStartRecXDriftFe90[];
extern const u32 gPointModelStartZoomFall60a80[];
extern const u32 gPointModelStartZoomQuarterSpin80d14[];
extern const u32 gPointModelStartZoomQuarterSpin80f78[];
extern const u32 gPointModelStartZoomSpin80308[];
extern const u32 gPointModelStartZoomSpin80578[];
extern const u32 gPointModelStartZoomSpin807fc[];
extern const u32 gSpawnStartBouncePoint[];
extern const u32 gSpawnStartBouncePoint3fb0[];
extern const u32 gSpawnStartBouncePoint40dc[];
extern const u32 gSpawnStartBouncePointB[];
extern const u32 gSpawnStartBouncePointPlain[];
extern const u32 gSpawnStartBounceZoomModel10[];
extern const u32 gSpawnStartBounceZoomPointA[];
extern const u32 gSpawnStartBounceZoomPointB[];
extern const u32 gSpawnStartDampedZoomTurnPoints3d24[];
extern const u32 gSpawnStartFallFloorPoint[];
extern const u32 gSpawnStartJumpZoomTurnPoints1cb8[];
extern const u32 gSpawnStartPulseModel6B[];
extern const u32 gSpawnStartScrollBouncePoint3978[];
extern const u32 gSpawnStartScrollPoint3858[];
extern const u32 gSpawnStartSlidePoint[];
extern const u32 gSpawnStartSpinRiseModel12[];
extern const u32 gSpawnStartSpinRiseModel3A[];
extern const u32 gSpawnStartSpinRiseModel3B[];
extern const u32 gSpawnStartSpinRiseModel3C[];
extern const u32 gSpawnStartSpinRiseModel3Fast[];
extern const u32 gSpawnStartSpringTurnPoints2c50[];
extern const u32 gSpawnStartSpringTurnPoints2eb8[];
extern const u32 gSpawnStartSpringTurnPoints3120[];
extern const u32 gSpawnStartSpringTurnPoints3388[];
extern const u32 gSpawnStartSpringTurnPoints35f0[];
extern const u32 gSpawnStartZoomQuarter101440[];
extern const u32 gSpawnStartZoomQuarterSpin81804[];
extern const u32 gSpawnStartZoomTilt101620[];
extern const u32 gSpawnStartZoomTiltRise811dc[];
extern const u32 gSpawnStartZoomTiltRise81a5c[];
extern const u32 gSpawnStateBounceReverse685c[];
extern const u32 gSpawnStateBounceTurn68cc[];
extern const u32 gSpawnStateDriftY680c[];
extern const u32 gSpawnStateDriftY6814[];
extern const u32 gSpawnStateDriftY681c[];
extern const u32 gSpawnStateDriftY6914[];
extern const u32 gSpawnStateDriftY691c[];
extern const u32 gSpawnStateFallSpinA68e4[];
extern const u32 gSpawnStateFallSpinB68f8[];
extern const u32 gSpawnStateFallY6824[];
extern const u32 gSpawnStateFallY682c[];
extern const u32 gSpawnStateFallY6834[];
extern const u32 gSpawnStateGrowZoom6800[];
extern const u32 gSpawnStatePulseZoom67f8[];
extern const u32 gSpawnStateSlideSpeed690c[];
extern const u32 gSpawnStateSpinHop456890[];
extern const u32 gSpawnStateSpinHop90687c[];
extern const u32 gSpawnStateSpinSwap68a4[];
extern const u32 gSpawnStateSpinTilt6768b8[];
extern const u32 gSpawnStateSwing686c[];
extern const u32 gSpawnStateTiltZoom8683c[];
extern const u32 gSpawnStateTiltZoom8684c[];
extern const u32 gSpawnStateTurnZoom46804[];
extern const u32 gSpawnStateTurnZoom46844[];
extern const u32 gSpawnStateTurnZoom46854[];
extern const u32 gStartObjBounceSpin16Point81d0[];
extern const u32 gStartObjBounceSpin16Point8350[];
extern const u32 gStartObjBounceSpinPoint8050[];
extern const u32 gStartObjBounceXPoint8c50[];
extern const u32 gStartObjBounceXPoint8da4[];
extern const u32 gStartObjDriftGrow9664[];
extern const u32 gStartObjDriftPoint9190[];
extern const u32 gStartObjDriftShrink9050[];
extern const u32 gStartObjDriftSpinLateShrink97a4[];
extern const u32 gStartObjDriftSpinShrink84d0[];
extern const u32 gStartObjDriftYKeep7f40[];
extern const u32 gStartObjFallPoint[];
extern const u32 gStartObjFallPointB[];
extern const u32 gStartObjFallXSpinPoint8ef8[];
extern const u32 gStartObjGrowSpinShrink9924[];
extern const u32 gStartObjShrinkYOffset588f0[];
extern const u32 gStartObjShrinkYOffset58a10[];
extern const u32 gStartObjShrinkYOffset58b30[];
extern const u32 gStartObjSpinModel5[];
extern const u32 gStartObjSpinZoom5863c[];
extern const u32 gStartObjSpinZoom59f20[];
extern const u32 gStartObjZoomSpin69a84[];
extern const u32 gStartObjZoomSpin69cc8[];
extern const u32 gStartObjZoomTiltModel292b4[];
extern const u32 gStartObjZoomTiltModel2948c[];
extern const u32 gSpawnStartRiseTurnPoints1f4c[];
extern const u32 gSpawnStartGrowSpinPoints2180[];
extern const u32 gSpawnStartGrowSpinPoints2428[];
extern const u32 gSpawnStartGrowSpinPoints26d0[];
extern const u32 gSpawnStartGrowSpinPoints2980[];
extern const u32 gSpawnStartGrowTurnPoints3ac0[];
extern const u32 gSpawnStartGrowSpinPointA1d4[];

/* Each of these starts one point model at (x, y, z), see fx_obj_spawn. */
void spawn_tbl_6b1c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_pulse_model6_b, 0x4159, 1, 0, 6, mirrored, 0, gSpawnStartPulseModel6B, 2);
}

void spawn_tbl_6b04(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x97, obj_bounce_point_b, 0x403F, 0, 0, 1, mirrored, mirrored,
                 gSpawnStartBouncePointB, 6);
}

void spawn_tbl_6afc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, obj_fall_floor_point, 0x403F, 0, 0, 1, mirrored, mirrored,
                 gSpawnStartFallFloorPoint, 2);
}

void spawn_cb_ae89(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_place_point_c, 0x417A, 0, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_cb_ad95(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_place_point_b, 0x4179, 0, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_cb_aca1(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_place_point, 0x4178, 0, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_cb_ab9d(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_fixed_point_b, 0x4179, 0, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_cb_aa99(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_fixed_point, 0x4178, 0, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_tbl_6af8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 9, obj_slide_point, 0x416B, 1, 0, 1, mirrored, mirrored, gSpawnStartSlidePoint, 1);
}

void spawn_tbl_6ae0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x65, obj_bounce_point, 0x4043, 0, 0, 1, mirrored, mirrored, gSpawnStartBouncePoint,
                 6);
}

void spawn_tbl_6ad0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x79, obj_fall_point_b, 0x400B, 1, 0, 1, mirrored, mirrored, gStartObjFallPointB,
                 4);
}

void spawn_tbl_6ac0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x79, obj_fall_point, 0x4002, 1, 0, 1, mirrored, mirrored, gStartObjFallPoint, 4);
}

void spawn_tbl_6aac(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x21, obj_spin_model5, 0x4177, 0, 0, 5, mirrored, mirrored, gStartObjSpinModel5, 5);
}

void spawn_tbl_6aa4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, obj_grow_spin_point_a1d4, 0x4040, 0, 0, 1, mirrored, mirrored,
                 gSpawnStartGrowSpinPointA1d4, 2);
}

void spawn_tbl_6a90(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x21, obj_spin_zoom5_9f20, 0x4176, 0, 0, 5, mirrored, mirrored,
                 gStartObjSpinZoom59f20, 5);
}

void spawn_tbl_6a80(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, obj_zoom_spin6_9cc8, 0x4167, 0, 0, 6, mirrored, mirrored,
                 gStartObjZoomSpin69cc8, 4);
}

void spawn_tbl_6a70(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x19, obj_zoom_spin6_9a84, 0x4167, 0, 0, 6, mirrored, mirrored,
                 gStartObjZoomSpin69a84, 4);
}

void spawn_tbl_6a60(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x45, obj_grow_spin_shrink_9924, 0x4168, 0, 0, 1, mirrored, mirrored,
                 gStartObjGrowSpinShrink9924, 4);
}

void spawn_tbl_6a44(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_drift_spin_late_shrink_97a4, 0x4165, 0, 0, 1, mirrored, 0,
                 gStartObjDriftSpinLateShrink97a4, 7);
}

void spawn_tbl_6a30(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x14, obj_drift_grow_9664, 0x415F, 1, 0, 1, mirrored, 0, gStartObjDriftGrow9664, 5);
}

void spawn_tbl_6a28(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_tilt_model2_948c, 0x415B, 0, 0, 2, mirrored, 0,
                 gStartObjZoomTiltModel2948c, 2);
}

void spawn_tbl_6a20(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_tilt_model2_92b4, 0x4159, 0, 0, 2, mirrored, 0,
                 gStartObjZoomTiltModel292b4, 2);
}

void spawn_tbl_6a10(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_9190, 0x415A, 0, 0, 1, mirrored, 0, gStartObjDriftPoint9190, 4);
}

void spawn_tbl_69fc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x11, obj_drift_shrink_9050, 0x415F, 1, 0, 1, mirrored, 0, gStartObjDriftShrink9050,
                 5);
}

void spawn_tbl_69e8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x29, obj_fall_x_spin_point_8ef8, 0x40B0, 1, 0, 1, mirrored, mirrored,
                 gStartObjFallXSpinPoint8ef8, 5);
}

void spawn_tbl_69d0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x3D, obj_bounce_x_point_8da4, 0x40C8, 8, 0, 1, mirrored, mirrored,
                 gStartObjBounceXPoint8da4, 6);
}

void spawn_tbl_69b8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x3D, obj_bounce_x_point_8c50, 0x40C6, 8, 0, 1, mirrored, mirrored,
                 gStartObjBounceXPoint8c50, 6);
}

void spawn_tbl_69b0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 9, obj_shrink_y_offset5_8b30, 0x40E1, 1, 0, 5, mirrored, mirrored,
                 gStartObjShrinkYOffset58b30, 2);
}

void spawn_tbl_69a8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 9, obj_shrink_y_offset5_8a10, 0x40E0, 1, 0, 5, mirrored, mirrored,
                 gStartObjShrinkYOffset58a10, 2);
}

void spawn_tbl_69a0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 9, obj_shrink_y_offset5_88f0, 0x40E6, 1, 0, 5, mirrored, mirrored,
                 gStartObjShrinkYOffset588f0, 2);
}

void spawn_tbl_698c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, obj_spin_zoom5_863c, 0x4175, 0, 0, 5, mirrored, mirrored,
                 gStartObjSpinZoom5863c, 5);
}

void spawn_tbl_6974(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, obj_drift_spin_shrink_84d0, 0x40AA, 0x2E, 0, 1, mirrored, mirrored,
                 gStartObjDriftSpinShrink84d0, 6);
}

void spawn_tbl_695c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x65, obj_bounce_spin16_point_8350, 0x40AD, 0, 0, 1, mirrored, mirrored,
                 gStartObjBounceSpin16Point8350, 6);
}

void spawn_tbl_6944(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x65, obj_bounce_spin16_point_81d0, 0x40AC, 0, 0, 1, mirrored, mirrored,
                 gStartObjBounceSpin16Point81d0, 6);
}

void spawn_tbl_692c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x65, obj_bounce_spin_point_8050, 0x40AF, 0, 0, 1, mirrored, mirrored,
                 gStartObjBounceSpinPoint8050, 6);
}

void spawn_tbl_6924(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1F, obj_drift_y_keep_7f40, 0x40F4, 0, 0, 1, mirrored, 0, gStartObjDriftYKeep7f40,
                 2);
}

void spawn_tbl_691c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_drift_y_3060_7e24, 0x4183, 0, 0, 1, mirrored, 0, gSpawnStateDriftY691c,
                 2);
}

void spawn_tbl_6914(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_drift_y_60c0_7d08, 0x4183, 0, 0, 1, mirrored, 0, gSpawnStateDriftY6914,
                 2);
}

void spawn_tbl_690c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_slide_speed_point, 0x4183, 0, 0, 1, mirrored, 0,
                 gSpawnStateSlideSpeed690c, 2);
}

void spawn_tbl_68f8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x33, obj_fall_spin_point_b, 0x4079, 0, 0, 1, mirrored, mirrored,
                 gSpawnStateFallSpinB68f8, 5);
}

void spawn_tbl_68e4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x33, obj_fall_spin_point_a, 0x4079, 0, 0, 1, mirrored, mirrored,
                 gSpawnStateFallSpinA68e4, 5);
}

void spawn_tbl_68cc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x65, obj_bounce_turn_point, 0x4110, 0, 0, 1, mirrored, mirrored,
                 gSpawnStateBounceTurn68cc, 6);
}

void spawn_tbl_68b8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, obj_spin_tilt67_model5, 0x4165, 0, 0, 5, mirrored, mirrored,
                 gSpawnStateSpinTilt6768b8, 5);
}

void spawn_tbl_68a4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, obj_spin_swap_model5, 0x4165, 0, 0, 5, mirrored, mirrored,
                 gSpawnStateSpinSwap68a4, 5);
}

void spawn_tbl_6890(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, obj_spin_hop_rot45_model5, 0x4165, 0, 0, 5, mirrored, mirrored,
                 gSpawnStateSpinHop456890, 5);
}

void spawn_tbl_687c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, obj_spin_hop_rot90_model5, 0x4165, 0, 0, 5, mirrored, mirrored,
                 gSpawnStateSpinHop90687c, 5);
}

void spawn_tbl_686c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x51, obj_swing_point, 0x416C, 0, 0, 1, mirrored, mirrored, gSpawnStateSwing686c,
                 4);
}

void spawn_tbl_685c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x51, obj_bounce_reverse_point, 0x416C, 1, 0, 1, mirrored, mirrored,
                 gSpawnStateBounceReverse685c, 4);
}

void spawn_tbl_6854(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_turn_zoom4_6748, 0x415B, 1, 0, 4, mirrored, 0, gSpawnStateTurnZoom46854, 2);
}

void spawn_tbl_684c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom8_6560, 0x415B, 1, 0, 8, mirrored, 0, gSpawnStateTiltZoom8684c, 2);
}

void spawn_tbl_6844(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_turn_zoom4_6310, 0x4159, 1, 0, 4, mirrored, 0, gSpawnStateTurnZoom46844, 2);
}

void spawn_tbl_683c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom8_6128, 0x4159, 1, 0, 8, mirrored, 0, gSpawnStateTiltZoom8683c, 2);
}

void spawn_tbl_6834(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x29, obj_fall_y_1830, 0x4183, 0, 0, 1, mirrored, mirrored, gSpawnStateFallY6834,
                 2);
}

void spawn_tbl_682c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x24, obj_fall_y_3060, 0x4183, 0, 0, 1, mirrored, mirrored, gSpawnStateFallY682c,
                 2);
}

void spawn_tbl_6824(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x20, obj_fall_y_60c0, 0x4183, 0, 0, 1, mirrored, mirrored, gSpawnStateFallY6824,
                 2);
}

void spawn_tbl_681c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_drift_y_1830, 0x4183, 0, 0, 1, mirrored, 0, gSpawnStateDriftY681c, 2);
}

void spawn_tbl_6814(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_drift_y_3060, 0x4183, 0, 0, 1, mirrored, 0, gSpawnStateDriftY6814, 2);
}

void spawn_tbl_680c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_drift_y_60c0, 0x4183, 0, 0, 1, mirrored, 0, gSpawnStateDriftY680c, 2);
}

void spawn_tbl_6804(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, obj_turn_zoom4_5830, 0x4165, 0, 0, 4, mirrored, mirrored,
                 gSpawnStateTurnZoom46804, 2);
}

void spawn_tbl_6800(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 5, obj_grow_zoom_point, 0x40D3, 0, 0, 1, mirrored, mirrored,
                 gSpawnStateGrowZoom6800, 1);
}

void spawn_tbl_67f8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x8D, obj_pulse_zoom_point, 0x40D3, 1, 0, 1, mirrored, mirrored,
                 gSpawnStatePulseZoom67f8, 2);
}

void spawn_tbl_67e8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, obj_spin_rise_model12, 0x40C4, 0, 0, 0xC, mirrored, mirrored,
                 gSpawnStartSpinRiseModel12, 4);
}

void spawn_tbl_67d8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, obj_spin_rise_model3_c, 0x40C4, 0, 0, 3, mirrored, mirrored,
                 gSpawnStartSpinRiseModel3C, 4);
}

void spawn_tbl_67c8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, obj_spin_rise_model3_b, 0x40C4, 0, 0, 3, mirrored, mirrored,
                 gSpawnStartSpinRiseModel3B, 4);
}

void spawn_tbl_67b8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, obj_spin_rise_model3_a, 0x40C4, 0, 0, 3, mirrored, mirrored,
                 gSpawnStartSpinRiseModel3A, 4);
}

void spawn_tbl_67a8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, obj_spin_rise_model3_fast, 0x40C4, 0, 0, 3, mirrored, mirrored,
                 gSpawnStartSpinRiseModel3Fast, 4);
}

void spawn_tbl_679c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x29, obj_bounce_point_plain, 0x416D, 0, 0, 1, mirrored, mirrored,
                 gSpawnStartBouncePointPlain, 3);
}

void spawn_tbl_6788(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x97, obj_bounce_zoom_model10, 0x416D, 0, 0, 0xA, mirrored, mirrored,
                 gSpawnStartBounceZoomModel10, 5);
}

void spawn_tbl_6774(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x83, obj_bounce_zoom_point_b, 0x416D, 0, 0, 1, mirrored, mirrored,
                 gSpawnStartBounceZoomPointB, 5);
}

void spawn_tbl_6760(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x83, obj_bounce_zoom_point_a, 0x416E, 0, 0, 1, mirrored, mirrored,
                 gSpawnStartBounceZoomPointA, 5);
}

void spawn_tbl_6754(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x97, obj_bounce_point_40dc, 0x416D, 0, 0, 1, mirrored, mirrored,
                 gSpawnStartBouncePoint40dc, 3);
}

void spawn_tbl_6748(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x97, obj_bounce_point_3fb0, 0x416D, 0, 0, 1, mirrored, mirrored,
                 gSpawnStartBouncePoint3fb0, 3);
}

void spawn_tbl_6738(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, obj_damped_zoom_turn_points_3d24, 0x416C, 0, 0, 3, mirrored, mirrored,
                 gSpawnStartDampedZoomTurnPoints3d24, 4);
}

void spawn_tbl_672c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xB5, obj_grow_turn_points_3ac0, 0x416C, 0, 0, 3, mirrored, mirrored,
                 gSpawnStartGrowTurnPoints3ac0, 3);
}

void spawn_tbl_671c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x43, obj_scroll_bounce_point_3978, 0x415F, 0, 0, 1, mirrored, mirrored,
                 gSpawnStartScrollBouncePoint3978, 4);
}

void spawn_tbl_6714(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x25, obj_scroll_point_3858, 0x415F, 0, 0, 1, mirrored, mirrored,
                 gSpawnStartScrollPoint3858, 2);
}

void spawn_tbl_6708(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xA1, obj_spring_turn_points_35f0, 0x415F, 0, 0, 2, mirrored, mirrored,
                 gSpawnStartSpringTurnPoints35f0, 3);
}

void spawn_tbl_66fc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xA1, obj_spring_turn_points_3388, 0x415F, 0, 0, 2, mirrored, mirrored,
                 gSpawnStartSpringTurnPoints3388, 3);
}

void spawn_tbl_66f0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xA1, obj_spring_turn_points_3120, 0x415F, 0, 0, 2, mirrored, mirrored,
                 gSpawnStartSpringTurnPoints3120, 3);
}

void spawn_tbl_66e4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xA1, obj_spring_turn_points_2eb8, 0x415F, 0, 0, 2, mirrored, mirrored,
                 gSpawnStartSpringTurnPoints2eb8, 3);
}

void spawn_tbl_66d8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xA1, obj_spring_turn_points_2c50, 0x415F, 0, 0, 2, mirrored, mirrored,
                 gSpawnStartSpringTurnPoints2c50, 3);
}

void spawn_tbl_66d4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF1, obj_grow_spin_points_2980, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gSpawnStartGrowSpinPoints2980, 1);
}

void spawn_tbl_66d0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF1, obj_grow_spin_points_26d0, 0x415F, 0, 0, 8, mirrored, mirrored,
                 gSpawnStartGrowSpinPoints26d0, 1);
}

void spawn_tbl_66cc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF1, obj_grow_spin_points_2428, 0x415F, 0, 0, 8, mirrored, mirrored,
                 gSpawnStartGrowSpinPoints2428, 1);
}

void spawn_tbl_66c8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF1, obj_grow_spin_points_2180, 0x415E, 0, 0, 0xA, mirrored, mirrored,
                 gSpawnStartGrowSpinPoints2180, 1);
}

void spawn_tbl_66c0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x3D, obj_rise_turn_points_1f4c, 0x4165, 0, 0, 2, mirrored, mirrored,
                 gSpawnStartRiseTurnPoints1f4c, 2);
}

void spawn_tbl_66ac(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x29, obj_jump_zoom_turn_points_1cb8, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gSpawnStartJumpZoomTurnPoints1cb8, 5);
}

void spawn_tbl_66a0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x79, obj_zoom_tilt_rise8_1a5c, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gSpawnStartZoomTiltRise81a5c, 3);
}

void spawn_tbl_6694(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x79, obj_zoom_quarter_spin8_1804, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gSpawnStartZoomQuarterSpin81804, 3);
}

void spawn_tbl_668c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1F, obj_zoom_tilt10_1620, 0x4165, 0, 0, 0xA, mirrored, mirrored,
                 gSpawnStartZoomTilt101620, 2);
}

void spawn_tbl_6684(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1F, obj_zoom_quarter10_1440, 0x4165, 0, 0, 0xA, mirrored, mirrored,
                 gSpawnStartZoomQuarter101440, 2);
}

void spawn_tbl_6678(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, obj_zoom_tilt_rise8_11dc, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gSpawnStartZoomTiltRise811dc, 3);
}

void spawn_tbl_666c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x47, obj_zoom_quarter_spin8_0f78, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gPointModelStartZoomQuarterSpin80f78, 3);
}

void spawn_tbl_6660(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1F, obj_zoom_quarter_spin8_0d14, 0x4165, 0, 0, 8, mirrored, mirrored,
                 gPointModelStartZoomQuarterSpin80d14, 3);
}

void spawn_tbl_664c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, obj_zoom_fall6_0a80, 0x4165, 0, 0, 6, mirrored, mirrored,
                 gPointModelStartZoomFall60a80, 5);
}

void spawn_tbl_6640(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin8_07fc, 0x4159, 0, 0, 8, mirrored, mirrored,
                 gPointModelStartZoomSpin807fc, 3);
}

void spawn_tbl_6634(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin8_0578, 0x4159, 0, 0, 8, mirrored, mirrored,
                 gPointModelStartZoomSpin80578, 3);
}

void spawn_tbl_6628(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin8_0308, 0x4159, 0, 0, 8, mirrored, mirrored,
                 gPointModelStartZoomSpin80308, 3);
}

void spawn_tbl_6620(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x11, obj_rec_x_drift_01d8, 0x4184, 1, 0, 1, mirrored, mirrored,
                 gPointModelStartRecXDrift01d8, 2);
}

void spawn_tbl_6618(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xC, obj_fall_accel_00cc, 0x4184, 0, 0, 1, mirrored, mirrored,
                 gPointModelStartFallAccel00cc, 2);
}

void spawn_tbl_6610(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xC, obj_fall_accel_ffc0, 0x4184, 1, 0, 1, mirrored, mirrored,
                 gPointModelStartFallAccelFfc0, 2);
}

void spawn_tbl_6608(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x11, obj_rec_x_drift_fe90, 0x4184, 0, 0, 1, mirrored, mirrored,
                 gPointModelStartRecXDriftFe90, 2);
}

void spawn_tbl_6600(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xC, obj_fall_accel_fd84, 0x4184, 1, 0, 1, mirrored, mirrored,
                 gPointModelStartFallAccelFd84, 2);
}

// Spawns a point-model object. Parameters 5 to 13 are passed on the stack as one block:
// callback, attribute, mode, a zero word, point count, two flag words, start data, count.

extern const u32 gDriftPointDataCeac[];
extern const u32 gDriftPointDataCfe0[];
extern const u32 gDriftPointDataD114[];
extern const u32 gDriftPointDataD248[];
extern const u32 gDriftXPointDataD37c[];
extern const u32 gPermSpin8DataE08c[];
extern const u32 gPointModelStartAccelTilt5F4e4[];
extern const u32 gPointModelStartAccelTilt9E2c4[];
extern const u32 gPointModelStartAccelTilt9E4f0[];
extern const u32 gPointModelStartAngleZoom4E71c[];
extern const u32 gPointModelStartAngleZoom4E998[];
extern const u32 gPointModelStartAngleZoom8Ec14[];
extern const u32 gPointModelStartDriftPointF2a4[];
extern const u32 gPointModelStartDriftPointF3c4[];
extern const u32 gPointModelStartFallAccelFc78[];
extern const u32 gPointModelStartGlideXF958[];
extern const u32 gPointModelStartRotxZoom12F0c0[];
extern const u32 gPointModelStartSinkOamFa68[];
extern const u32 gPointModelStartTurnZoom12Ee84[];
extern const u32 gPointModelStartZoomTilt4F6dc[];
extern const u32 gPointShrinkDataCb70[];
extern const u32 gSizedPointDataD494[];
extern const u32 gSpinModel4DataD990[];
extern const u32 gStartDataObjModel5ZoomDropAf10[];
extern const u32 gStartDataObjModel8ZoomVel7Oam130Aaa0[];
extern const u32 gStartDataObjModel8ZoomVel7Oam130Acd8[];
extern const u32 gStartDataObjModel8ZoomXslideA770[];
extern const u32 gStartDataObjZoomFixed10Accel9304[];
extern const u32 gStartDataObjZoomFixed5Size1008254[];
extern const u32 gStartDataObjZoomFixed6Accel910c[];
extern const u32 gStartDataObjZoomSpin5Size20084cc[];
extern const u32 gStartDataObjZoomSpin6Shrink8754[];
extern const u32 gStartDataObjZoomSpin6Shrink89c0[];
extern const u32 gStartDataObjZoomSpin6Shrink8c30[];
extern const u32 gStartDataObjZoomSpin6Shrink8ea0[];
extern const u32 gStartDataSpinOffset9ea4[];
extern const u32 gStartDataSpinOffsetA0cc[];
extern const u32 gStartDataSpinScroll9a7c[];
extern const u32 gStartDataSpinScroll9c94[];
extern const u32 gStartDataZoomBounce94fc[];
extern const u32 gStartDataZoomBounce97bc[];
extern const u32 gStartDataZoomTurnA2f8[];
extern const u32 gStartDataZoomTurnA534[];
extern const u32 gTiltModel5DataD5a0[];
extern const u32 gTiltModel5DataD798[];
extern const u32 gPointGrowStartEntry[];
extern const u32 gPointSlideXStartEntryA[];
extern const u32 gPointSlideXStartEntryB[];
extern const u32 gRisingOamStartEntry[];
extern const u32 gZoomFallModel5DataB0e0[];
extern const u32 gZoomModel8DataC07c[];
extern const u32 gZoomModel8DataC274[];
extern const u32 gZoomModel8DataC46c[];
extern const u32 gZoomModel8DataDbf0[];
extern const u32 gZoomModel8Oam180DataC85c[];
extern const u32 gZoomModel8Oam190DataC664[];
extern const u32 gZoomModel8Vel9DataB2d8[];
extern const u32 gZoomModel8Vel9DataB4f0[];
extern const u32 gZoomModel8Vel9DataB708[];
extern const u32 gZoomTilt2DataB920[];
extern const u32 gZoomTilt2DataBcd4[];
extern const u32 gZoomTilt2DataBea8[];
extern const u32 gZoomTilt2OamC0DataBaf4[];

/* Each of these starts one point model at (x, y, z), see fx_obj_spawn. */
void spawn_tbl_65f8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xC, obj_fall_accel_fc78, 0x4184, 0, 0, 1, mirrored, mirrored,
                 gPointModelStartFallAccelFc78, 2);
}

void spawn_tbl_65f4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x41, obj_rise_oam_fb70, 0x40DC, 0, 0, 1, mirrored, mirrored, gRisingOamStartEntry,
                 1);
}

void spawn_tbl_65f0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 9, obj_sink_oam_fa68, 0x4182, 0, 0, 1, mirrored, mirrored,
                 gPointModelStartSinkOamFa68, 1);
}

void spawn_tbl_65e8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x79, obj_glide_x_f958, 0x400C, 5, 0, 1, mirrored, mirrored,
                 gPointModelStartGlideXF958, 2);
}

void spawn_tbl_65dc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_tilt4_f6dc, 0x415C, 5, 0, 4, mirrored, 0, gPointModelStartZoomTilt4F6dc,
                 3);
}

void spawn_tbl_65c4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, obj_accel_tilt5_f4e4, 0x4165, 0, 0, 5, mirrored, mirrored,
                 gPointModelStartAccelTilt5F4e4, 6);
}

void spawn_tbl_65b4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_f3c4, 0x4159, 5, 0, 1, 0, 0, gPointModelStartDriftPointF3c4, 4);
}

void spawn_tbl_65a4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_f2a4, 0x4159, 5, 0, 1, 0, 0, gPointModelStartDriftPointF2a4, 4);
}

void spawn_tbl_659c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_rotx_zoom12_f0c0, 0x415B, 0, 0, 0xC, mirrored, 0,
                 gPointModelStartRotxZoom12F0c0, 2);
}

void spawn_tbl_6594(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_turn_zoom12_ee84, 0x415B, 1, 0, 0xC, mirrored, 0,
                 gPointModelStartTurnZoom12Ee84, 2);
}

void spawn_tbl_6588(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_angle_zoom8_ec14, 0x415B, 0, 0, 8, mirrored, 0,
                 gPointModelStartAngleZoom8Ec14, 3);
}

void spawn_tbl_657c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_angle_zoom4_e998, 0x4159, 0, 0, 4, mirrored, 0,
                 gPointModelStartAngleZoom4E998, 3);
}

void spawn_tbl_6570(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_angle_zoom4_e71c, 0x415B, 0, 0, 4, mirrored, 0,
                 gPointModelStartAngleZoom4E71c, 3);
}

void spawn_tbl_6558(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_accel_tilt9_e4f0, 0x417D, 0, 0, 9, mirrored, mirrored,
                 gPointModelStartAccelTilt9E4f0, 6);
}

void spawn_tbl_6540(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_accel_tilt9_e2c4, 0x417C, 0, 0, 9, mirrored, mirrored,
                 gPointModelStartAccelTilt9E2c4, 6);
}

void spawn_tbl_6534(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, obj_perm_spin8_e08c, 0x4175, 0, 0, 8, 0, mirrored, gPermSpin8DataE08c, 3);
}

void spawn_cb_df7d(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_fixed_point_df7c, 0x415B, 5, 0, 1, mirrored, 0, NULL, 0);
}

void spawn_cb_de6d(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_fixed_point_de6c, 0x4159, 5, 0, 1, mirrored, 0, NULL, 0);
}

void spawn_tbl_6528(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_model8_dbf0, 0x415B, 1, 0, 8, mirrored, 0, gZoomModel8DataDbf0, 3);
}

void spawn_tbl_6518(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x17, obj_spin_model4_d990, 0x4175, 0, 0, 4, 0, mirrored, gSpinModel4DataD990, 4);
}

void spawn_tbl_6500(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, obj_tilt_model5_d798, 0x4172, 3, 0, 5, mirrored, mirrored,
                 gTiltModel5DataD798, 6);
}

void spawn_tbl_64e8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, obj_tilt_model5_d5a0, 0x4172, 3, 0, 5, mirrored, mirrored,
                 gTiltModel5DataD5a0, 6);
}

void spawn_tbl_64e4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_sized_point_d494, 0x4159, 4, 0, 1, mirrored, 0, gSizedPointDataD494, 1);
}

void spawn_tbl_64dc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_x_point_d37c, 0x415B, 0, 0, 1, mirrored, 0, gDriftXPointDataD37c, 2);
}

void spawn_tbl_64cc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_d248, 0x4159, 0, 0, 1, mirrored, 0, gDriftPointDataD248, 4);
}

void spawn_tbl_64bc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_d114, 0x4159, 0, 0, 1, mirrored, 0, gDriftPointDataD114, 4);
}

void spawn_tbl_64ac(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_cfe0, 0x415B, 0, 0, 1, mirrored, 0, gDriftPointDataCfe0, 4);
}

void spawn_tbl_649c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_ceac, 0x415B, 0, 0, 1, mirrored, 0, gDriftPointDataCeac, 4);
}

void spawn_tbl_6498(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_slide_x_oam_160_cd9c, 0x4159, 1, 0, 1, mirrored, 0,
                 gPointSlideXStartEntryB, 1);
}

void spawn_tbl_6494(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_slide_x_oam_a0_cc8c, 0x4159, 1, 0, 1, mirrored, 0,
                 gPointSlideXStartEntryA, 1);
}

void spawn_tbl_6490(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xC, obj_point_shrink_cb70, 0x416B, 0, 0, 1, mirrored, mirrored,
                 gPointShrinkDataCb70, 1);
}

void spawn_cb_ca55(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 3, obj_point_fixed_ca54, 0x416A, 0, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_tbl_6488(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_oam_180_c85c, 0x4159, 1, 0, 8, mirrored, 0,
                 gZoomModel8Oam180DataC85c, 2);
}

void spawn_tbl_6480(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_oam_190_c664, 0x4159, 1, 0, 8, mirrored, 0,
                 gZoomModel8Oam190DataC664, 2);
}

void spawn_tbl_6478(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_c46c, 0x4159, 1, 0, 8, mirrored, 0, gZoomModel8DataC46c, 2);
}

void spawn_tbl_6470(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_c274, 0x415A, 1, 0, 8, mirrored, 0, gZoomModel8DataC274, 2);
}

void spawn_tbl_6468(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_c07c, 0x4159, 1, 0, 8, mirrored, 0, gZoomModel8DataC07c, 2);
}

void spawn_tbl_6460(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom2_bea8, 0x4159, 0, 0, 2, mirrored, mirrored, gZoomTilt2DataBea8, 2);
}

void spawn_tbl_6458(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom2_bcd4, 0x4159, 0, 0, 2, mirrored, mirrored, gZoomTilt2DataBcd4, 2);
}

void spawn_tbl_6450(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom2_oam_c0_baf4, 0x4159, 0, 0, 2, mirrored, 0,
                 gZoomTilt2OamC0DataBaf4, 2);
}

void spawn_tbl_6448(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom2_b920, 0x4159, 0, 0, 2, mirrored, 0, gZoomTilt2DataB920, 2);
}

void spawn_tbl_6440(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x15, obj_model8_zoom_vel9_b708, 0x4175, 0, 0, 8, mirrored, mirrored,
                 gZoomModel8Vel9DataB708, 2);
}

void spawn_tbl_6438(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, obj_model8_zoom_vel9_b4f0, 0x4175, 0, 0, 8, mirrored, mirrored,
                 gZoomModel8Vel9DataB4f0, 2);
}

void spawn_tbl_6430(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x11, obj_model8_zoom_vel9_b2d8, 0x4175, 0, 0, 8, mirrored, mirrored,
                 gZoomModel8Vel9DataB2d8, 2);
}

void spawn_tbl_6418(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, obj_model5_zoom_fall_oam_b0e0, 0x4172, 3, 0, 5, mirrored, mirrored,
                 gZoomFallModel5DataB0e0, 6);
}

void spawn_tbl_6408(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, obj_model5_zoom_drop_af10, 0x4175, 0, 0, 5, mirrored, mirrored,
                 gStartDataObjModel5ZoomDropAf10, 4);
}

void spawn_tbl_63fc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_vel7_oam_130_acd8, 0x415B, 0, 0, 8, mirrored, 0,
                 gStartDataObjModel8ZoomVel7Oam130Acd8, 3);
}

void spawn_tbl_63f0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_vel7_oam_130_aaa0, 0x415B, 4, 0, 8, mirrored, 0,
                 gStartDataObjModel8ZoomVel7Oam130Aaa0, 3);
}

void spawn_cb_a99d(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_static_oam_160_a99c, 0x415B, 5, 0, 1, mirrored, 0, NULL, 0);
}

void spawn_tbl_63e4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_xslide_a770, 0x4159, 0, 0, 8, mirrored, 0,
                 gStartDataObjModel8ZoomXslideA770, 3);
}

void spawn_tbl_63d8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, zoom_turn_a534, 0x4159, 0, 0, 8, mirrored, 0, gStartDataZoomTurnA534, 3);
}

void spawn_tbl_63cc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, zoom_turn_a2f8, 0x4159, 0, 0, 8, mirrored, 0, gStartDataZoomTurnA2f8, 3);
}

void spawn_tbl_63c0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, spin_offset_a0cc, 0x4174, 0, 0, 4, 0, mirrored, gStartDataSpinOffsetA0cc, 3);
}

void spawn_tbl_63b4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, spin_offset_9ea4, 0x4174, 0, 0, 4, 0, mirrored, gStartDataSpinOffset9ea4, 3);
}

void spawn_tbl_63ac(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x13, spin_scroll_9c94, 0x4174, 0, 0, 4, 0, mirrored, gStartDataSpinScroll9c94, 2);
}

void spawn_spin_scroll_9a7c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0xF, spin_scroll_9a7c, 0x4174, 0, 0, 4, 0, mirrored, gStartDataSpinScroll9a7c, 2);
}

void spawn_zoom_bounce_97bc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, zoom_bounce_97bc, 0x4173, 4, 0, 4, mirrored, mirrored, gStartDataZoomBounce97bc,
                 7);
}

void spawn_zoom_bounce_94fc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, zoom_bounce_94fc, 0x4173, 4, 0, 4, mirrored, mirrored, gStartDataZoomBounce94fc,
                 7);
}

void spawn_obj_zoom_fixed10_accel_9304(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_zoom_fixed10_accel_9304, 0x4172, 0, 0, 0xA, mirrored, mirrored,
                 gStartDataObjZoomFixed10Accel9304, 5);
}

void spawn_obj_zoom_fixed6_accel_910c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x10, obj_zoom_fixed6_accel_910c, 0x4172, 0, 0, 6, mirrored, mirrored,
                 gStartDataObjZoomFixed6Accel910c, 6);
}

void spawn_obj_zoom_spin6_shrink_8ea0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x25, obj_zoom_spin6_shrink_8ea0, 0x4165, 0, 0, 6, mirrored, mirrored,
                 gStartDataObjZoomSpin6Shrink8ea0, 5);
}

void spawn_obj_zoom_spin6_shrink_8c30(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1B, obj_zoom_spin6_shrink_8c30, 0x4165, 0, 0, 6, mirrored, mirrored,
                 gStartDataObjZoomSpin6Shrink8c30, 5);
}

void spawn_obj_zoom_spin6_shrink_89c0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1B, obj_zoom_spin6_shrink_89c0, 0x4165, 0, 0, 6, mirrored, mirrored,
                 gStartDataObjZoomSpin6Shrink89c0, 5);
}

void spawn_obj_zoom_spin6_shrink_8754(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1B, obj_zoom_spin6_shrink_8754, 0x4165, 0, 0, 6, mirrored, mirrored,
                 gStartDataObjZoomSpin6Shrink8754, 5);
}

void spawn_obj_zoom_spin5_size200_84cc(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x22, obj_zoom_spin5_size200_84cc, 0x4165, 0, 0, 5, mirrored, mirrored,
                 gStartDataObjZoomSpin5Size20084cc, 5);
}

void spawn_obj_zoom_fixed5_size100_8254(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_zoom_fixed5_size100_8254, 0x4164, 0, 0, 5, mirrored, mirrored,
                 gStartDataObjZoomFixed5Size1008254, 4);
}

void spawn_obj_point_grow_814c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 5, obj_point_grow_814c, 0x4169, 0, 0, 1, mirrored, mirrored, gPointGrowStartEntry,
                 1);
}
