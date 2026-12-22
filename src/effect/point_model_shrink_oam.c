/* Zoom and shrink point-model effects in their OAM size variants, with the spawn functions for
 * the zoom and shrink effects. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/particle_points.h"
#include "effect/point_model_shrink_oam.h"
#include "effect/point_model_zoom_grow_spin.h"
#include "globals.h"

#define TILT_ANGLE 16       /* the tilt around the x axis, in 1/256 turns */

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// obj->mirrored is set) and shrinks the sprite from 1:1 by one more 1/256 step each frame (scale 0x100 -
// frames). State in obj->data: the frame count, then the piece's x, y, z.
void fx_puff_shrink_100(struct PointModel *obj)
{
    u32 *data;
    u32 frames;
    struct Sprite *sprite;

    data = obj->data;
    frames = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    frames++;
    sprite->scaleX = 0x100 - frames;
    sprite->scaleY = 0x100 - frames;
    data = obj->data;
    *data = frames;
}

/* Effect update: draws one sprite piece at the object's position plus an 8.8 fixed point offset (x mirrored
 * when obj->mirrored is set) and shrinks the sprite from 1.25x by 1/256 per frame. obj->data holds the age,
 * then the piece's offset (x, y, z). */
void fx_puff_shrink_125(struct PointModel *obj)
{
    u32 *data;
    u32 age;
    struct Sprite *sprite;

    data = obj->data;
    age = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    age++;
    sprite->scaleX = 0x140 - age;
    sprite->scaleY = 0x140 - age;
    data = obj->data;
    *data = age;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and shrinks the sprite from 1.5x by 1/256 per frame (scale 0x180 - age). obj->data
 * holds the age, then the piece's offset (x, y, z). */
void fx_puff_shrink_150(struct PointModel *obj)
{
    u32 *data;
    u32 age;
    struct Sprite *sprite;

    data = obj->data;
    age = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    age++;
    sprite->scaleX = 0x180 - age;
    sprite->scaleY = 0x180 - age;
    data = obj->data;
    *data = age;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
 * obj->mirrored is set) and shrinks the sprite from 1.75x by 1/256 per frame (scale 0x1C0 - age). obj->data
 * holds the age, then the piece's offset (x, y, z). */
void fx_puff_shrink_175(struct PointModel *obj)
{
    u32 *data;
    u32 age;
    struct Sprite *sprite;

    data = obj->data;
    age = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    age++;
    sprite->scaleX = 0x1C0 - age;
    sprite->scaleY = 0x1C0 - age;
    data = obj->data;
    *data = age;
}

/*
 * One frame of an object made of five pieces that grows (scale), spins about the vertical axis (angle, +6 per
 * frame), tilts around x and turns around z. Each piece's point is scaled, rotated with the sine/cosine
 * tables (256 steps a turn), placed at the object's position and written as an OAM point. The object's data
 * holds the state: scale, scaleSpeed, sizeAcc, frame, angle. The sprite's scale follows sizeAcc; the object
 * faces left when obj->mirrored is set.
 */
void fx_star_ring5_spin_100(struct PointModel *obj)
{
    s32 scale;
    s32 scaleSpeed;
    s32 sizeAcc;
    s32 frame;
    s32 angle;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sizeAcc = *data++;
    frame = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 5, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 36);
    });
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    sizeAcc += frame;
    frame++;
    angle += 6;
    sprite->rotation = (obj->mirrored ? -sizeAcc : sizeAcc) / 8 << 8;
    sprite->scaleX = 0x100 - sizeAcc;
    sprite->scaleY = 0x100 - sizeAcc;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = sizeAcc;
    *data++ = frame;
    *data = angle;
}

/*
 * One frame of an object made of five pieces that grows (scale), spins about the vertical axis (angle, +6 per
 * frame), tilts around x and turns around z. Each piece's point is scaled, rotated with the sine/cosine
 * tables (256 steps a turn), placed at the object's position and written as an OAM point. The object's data
 * holds the state: scale, scaleSpeed, sizeAcc, frame, angle. The sprite's scale follows sizeAcc (ending at
 * 0x1C0); the object faces left when obj->mirrored is set.
 */
void fx_star_ring5_spin_175(struct PointModel *obj)
{
    s32 scale;
    s32 scaleSpeed;
    s32 sizeAcc;
    s32 frame;
    s32 angle;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sizeAcc = *data++;
    frame = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 5, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 36);
    });
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    sizeAcc += frame;
    frame++;
    angle += 6;
    sprite->rotation = (obj->mirrored ? -sizeAcc : sizeAcc) / 8 << 8;
    sprite->scaleX = 0x1C0 - sizeAcc;
    sprite->scaleY = 0x1C0 - sizeAcc;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = sizeAcc;
    *data++ = frame;
    *data = angle;
}

// Effect update: five sprite pieces spin about the vertical axis, tilt and turn in 3D, and are drawn around
// the object's position (mirrored in x when obj->mirrored is set). The effect zooms out from a
// 2x size: its scale and shrink step grow each frame and its angle keeps spinning. obj->data holds,
// in order, scale, scaleSpeed, shrink, shrinkSpeed and spin, then the five pieces' offsets (x, y, z).
void fx_star_ring5_spin_200(struct PointModel *obj)
{
    s32 scale;
    s32 scaleSpeed;
    s32 shrink;
    s32 shrinkSpeed;
    s32 spin;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    spin = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 5, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, TILT_ANGLE);
        MODEL_ROTATE(x, y, 36);
    });
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 4) / 5;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x200 - shrink;
    sprite->scaleY = 0x200 - shrink;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

#define TURN_ANGLE 32       /* the turn around the z axis, in 1/256 turns */

extern const u32 gFxPuffRing4Spin150Start[];
extern const u32 gFxPuffRing5Spin175Start[];
extern const u32 gFxPuffRing5TurnSmallStart[];
extern const u32 gFxPuffRing5TurnLargeStart[];
extern const u32 gFxPuffRing6TurnStart[];
extern const u32 gFxStarPairSpreadStart[];
extern const u32 gFxStarCircle4SpreadStart[];
extern const u32 gFxPuffRing4Spin125Start[];
extern const u32 gFxStarHoop5Spin100Start[];
extern const u32 gFxStarHoop5Spin150Start[];
extern const u32 gFxStarRing5Spin100Start[];
extern const u32 gFxPuffRing5Spin125Start[];
extern const u32 gFxStarRing5Spin175Start[];
extern const u32 gFxStarRing5Spin200Start[];
extern const u32 gFxStarHoop6Spin200Start[];
extern const u32 gFxPuffRing5SpreadStart[];
extern const u32 gFxPuffRing6SpinStart[];
extern const u32 gFxStarTossShrinkStart[];
extern const u32 gFxStarTossShrinkFlipStart[];
extern const u32 gFxFlameWispStart[];
extern const u32 gFxStarForkStart[];
extern const u32 gFxStarForkFlipStart[];
extern const u32 gFxIceDropsStart[];
extern const u32 gFxStarSlide100Start[];
extern const u32 gFxStarSlide100FlipStart[];
extern const u32 gFxStarSlide150Start[];
extern const u32 gFxStarSlide150FlipStart[];
extern const u32 gFxStarSlide200Start[];
extern const u32 gFxStarSlide200FlipStart[];
extern const u32 gFxStarRiseShrinkStart[];
extern const u32 gFxPuffShrink100Start[];
extern const u32 gFxPuffShrink125Start[];
extern const u32 gFxPuffShrink150Start[];
extern const u32 gFxPuffShrink175Start[];

// Effect update: five sprite pieces spin about the vertical axis, tilt and turn in 3D, and are drawn around
// the object's position (mirrored in x when obj->mirrored is set). The effect zooms out from a 1.25x size:
// its scale and shrink step grow each frame and its angle keeps spinning. obj->data holds, in order, scale,
// scaleSpeed, shrink, shrinkSpeed and spin, then the five pieces' offsets (x, y, z).
void fx_puff_ring5_spin_125(struct PointModel *obj)
{
    s32 scale;
    s32 scaleSpeed;
    s32 shrink;
    s32 shrinkSpeed;
    s32 spin;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    spin = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 5, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, TILT_ANGLE);
        MODEL_ROTATE(x, y, TURN_ANGLE);
    });
    scale += scaleSpeed;
    scaleSpeed = scaleSpeed / 2;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x140 - shrink;
    sprite->scaleY = 0x140 - shrink;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

void fx_puff_ring4_spin_150(struct PointModel *obj)
{
    s32 scale;
    s32 scaleSpeed;
    s32 sizeAcc;
    s32 frame;
    s32 angle;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sizeAcc = *data++;
    frame = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 4, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 32);
    });
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    sizeAcc += frame;
    frame++;
    angle += 6;
    sprite->rotation = (obj->mirrored ? -sizeAcc : sizeAcc) / 8 << 8;
    sprite->scaleX = 0x180 - sizeAcc;
    sprite->scaleY = 0x180 - sizeAcc;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = sizeAcc;
    *data++ = frame;
    *data = angle;
}

// Effect update: five sprite pieces spin about the vertical axis, tilt and turn in 3D, and are drawn around
// the object's position (mirrored in x when obj->mirrored is set). The whole effect zooms out: its scale and
// shrink step grow each frame and its angle keeps spinning. obj->data holds, in order, scale, scaleSpeed,
// shrink, shrinkSpeed and spin, then the five pieces' offsets (x, y, z).
void fx_puff_ring5_spin_175(struct PointModel *obj)
{
    s32 scale;
    s32 scaleSpeed;
    s32 shrink;
    s32 shrinkSpeed;
    s32 spin;
    struct Sprite *sprite;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    spin = *data++;
    sprite = obj->sprite;
    MODEL_DRAW(obj, sprite, data, 5, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, TILT_ANGLE);
        MODEL_ROTATE(x, y, TURN_ANGLE);
    });
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x1C0 - shrink;
    sprite->scaleY = 0x1C0 - shrink;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

/*
 * Draws a spinning burst of 5 sprites. obj->data holds the burst's scale, scale velocity and
 * spin angle, then 5 x/y/z points. Each point is scaled by scale/256, rotated about the
 * vertical axis by the spin angle, tilted by a fixed angle (32/256 of a turn), raised by 8 px,
 * mirrored when the object is flipped, offset by the object's position and placed on screen
 * through the camera. Afterwards the burst grows by its velocity (which decays by 3/4) and spins on.
 */
void fx_puff_ring5_turn_small(struct PointModel *obj)
{
    s32 scaleVel;
    s32 spin;
    s32 scale;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    spin = *data++;
    MODEL_DRAW(obj, obj->sprite, data, 5, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
        y -= 0x800;
    });
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    spin += 2;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/*
 * Draws a spinning burst of 5 sprites, the same way as fx_puff_ring5_turn_small (a second copy the
 * game keeps for another effect). obj->data holds the burst's scale, scale velocity and spin
 * angle, then 5 x/y/z points. Each point is scaled by scale/256, rotated about the vertical axis
 * by the spin angle, tilted by a fixed angle (32/256 of a turn), raised by 8 px, mirrored when
 * the object is flipped, offset by the object's position and placed on screen through the
 * camera. Afterwards the burst grows by its velocity (which decays by 3/4) and spins on.
 */
void fx_puff_ring5_turn_large(struct PointModel *obj)
{
    s32 scaleVel;
    s32 spin;
    s32 scale;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    spin = *data++;
    MODEL_DRAW(obj, obj->sprite, data, 5, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
        y -= 0x800;
    });
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    spin += 2;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/*
 * Draws a spinning burst of 6 sprites. obj->data holds the burst's scale, scale velocity and
 * spin angle, then 6 x/y/z points. Each point is scaled by scale/256, rotated about the
 * vertical axis by the spin angle, tilted by a fixed angle (32/256 of a turn), raised by 8 px,
 * mirrored when the object is flipped, offset by the object's position and placed on screen
 * through the camera. Afterwards the burst grows by its velocity (which decays by 3/4) and spins on.
 */
void fx_puff_ring6_turn(struct PointModel *obj)
{
    s32 scaleVel;
    s32 spin;
    s32 scale;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    spin = *data++;
    MODEL_DRAW(obj, obj->sprite, data, 6, {
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
        y -= 0x800;
    });
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    spin += 2;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/* Each of these starts one point model at (x, y, z), see fx_obj_spawn. */
void spawn_fx_puff_ring6_turn(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_ring6_turn, 0x2080, 3, 0, 6, mirrored, mirrored, gFxPuffRing6TurnStart,
                 3);
}

void spawn_fx_puff_ring5_turn_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_ring5_turn_large, 0x2080, 2, 0, 5, mirrored, mirrored,
                 gFxPuffRing5TurnLargeStart, 3);
}

void spawn_fx_puff_ring5_turn_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_ring5_turn_small, 0x2080, 1, 0, 5, mirrored, mirrored,
                 gFxPuffRing5TurnSmallStart, 3);
}

void spawn_fx_puff_ring5_spin_175(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_ring5_spin_175, 0x2080, 1, 0, 5, mirrored, mirrored,
                 gFxPuffRing5Spin175Start, 5);
}

void spawn_fx_puff_ring4_spin_150(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_ring4_spin_150, 0x2080, 1, 0, 4, mirrored, mirrored,
                 gFxPuffRing4Spin150Start, 5);
}

void spawn_fx_puff_ring5_spin_125(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_ring5_spin_125, 0x2080, 1, 0, 5, mirrored, mirrored,
                 gFxPuffRing5Spin125Start, 5);
}

void spawn_fx_star_ring5_spin_200(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_ring5_spin_200, 0x207d, 7, 0, 5, mirrored, mirrored,
                 gFxStarRing5Spin200Start, 5);
}

void spawn_fx_star_ring5_spin_175(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_ring5_spin_175, 0x207d, 7, 0, 5, mirrored, mirrored,
                 gFxStarRing5Spin175Start, 5);
}

void spawn_fx_star_ring5_spin_100(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_ring5_spin_100, 0x207d, 2, 0, 5, mirrored, mirrored,
                 gFxStarRing5Spin100Start, 5);
}

void spawn_fx_puff_shrink_175(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_shrink_175, 0x2080, 0, 0, 1, mirrored, mirrored, gFxPuffShrink175Start,
                 1);
}

void spawn_fx_puff_shrink_150(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_shrink_150, 0x2080, 0, 0, 1, mirrored, mirrored, gFxPuffShrink150Start,
                 1);
}

void spawn_fx_puff_shrink_125(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_shrink_125, 0x2080, 0, 0, 1, mirrored, mirrored, gFxPuffShrink125Start,
                 1);
}

void spawn_fx_puff_shrink_100(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_shrink_100, 0x2080, 0, 0, 1, mirrored, mirrored, gFxPuffShrink100Start,
                 1);
}

void spawn_fx_puff_ring6_spin(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_ring6_spin, 0x2080, 5, 0, 6, mirrored, mirrored, gFxPuffRing6SpinStart,
                 3);
}

void spawn_fx_puff_ring4_spin_125(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_ring4_spin_125, 0x2080, 2, 0, 4, mirrored, mirrored,
                 gFxPuffRing4Spin125Start, 5);
}

void spawn_fx_star_rise_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_rise_shrink, 0x207d, 9, 0, 1, mirrored, mirrored, gFxStarRiseShrinkStart,
                 1);
}

void spawn_fx_star_rise(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_rise, 0x207c, 9, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_fx_star_slide_200_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_slide_200_flip, 0x207f, 1, 0, 1, mirrored, mirrored,
                 gFxStarSlide200FlipStart, 1);
}

void spawn_fx_star_slide_200(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_slide_200, 0x207e, 1, 0, 1, mirrored, 0, gFxStarSlide200Start, 1);
}

void spawn_fx_star_slide_150_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_slide_150_flip, 0x207f, 1, 0, 1, mirrored, mirrored,
                 gFxStarSlide150FlipStart, 1);
}

void spawn_fx_star_slide_150(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_slide_150, 0x207f, 1, 0, 1, mirrored, 0, gFxStarSlide150Start, 1);
}

void spawn_fx_star_slide_100_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_slide_100_flip, 0x207f, 1, 0, 1, mirrored, mirrored,
                 gFxStarSlide100FlipStart, 1);
}

void spawn_fx_star_slide_100(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_slide_100, 0x207f, 1, 0, 1, mirrored, 0, gFxStarSlide100Start, 1);
}

void spawn_fx_star_hoop6_spin_200(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1d, fx_star_hoop6_spin_200, 0x207d, 7, 0, 6, mirrored, mirrored,
                 gFxStarHoop6Spin200Start, 5);
}

void spawn_fx_star_hoop5_spin_150(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1f, fx_star_hoop5_spin_150, 0x207d, 7, 0, 5, mirrored, mirrored,
                 gFxStarHoop5Spin150Start, 5);
}

void spawn_fx_star_hoop5_spin_100(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x19, fx_star_hoop5_spin_100, 0x207d, 7, 0, 5, mirrored, mirrored,
                 gFxStarHoop5Spin100Start, 5);
}

void spawn_fx_puff_ring5_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_ring5_spread, 0x2080, 2, 0, 5, mirrored, mirrored,
                 gFxPuffRing5SpreadStart, 2);
}

void spawn_fx_ice_drops(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_ice_drops, 0x208e, 1, 0, 1, mirrored, mirrored, gFxIceDropsStart, 1);
}

void spawn_fx_star_fork_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_fork_flip, 0x207f, 2, 0, 1, mirrored, mirrored, gFxStarForkFlipStart, 1);
}

void spawn_fx_star_fork(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_fork, 0x207f, 2, 0, 1, mirrored, 0, gFxStarForkStart, 1);
}

void spawn_fx_flame_wisp(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_flame_wisp, 0x2092, 0, 0, 1, mirrored, mirrored, gFxFlameWispStart, 1);
}

void spawn_fx_star_pair_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_pair_spread, 0x207c, 12, 0, 2, mirrored, mirrored,
                 gFxStarPairSpreadStart, 2);
}

void spawn_fx_star_circle4_spread(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_circle4_spread, 0x207d, 10, 0, 4, mirrored, mirrored,
                 gFxStarCircle4SpreadStart, 3);
}

void spawn_fx_star_toss_shrink_flip(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_toss_shrink_flip, 0x207d, 0, 0, 1, mirrored, mirrored,
                 gFxStarTossShrinkFlipStart, 2);
}

void spawn_fx_star_toss_shrink(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_star_toss_shrink, 0x207d, 0, 0, 1, mirrored, 0, gFxStarTossShrinkStart, 2);
}

extern const u32 gFxPuffPairLargeStart[];
extern const u32 gFxPuffPairMediumStart[];
extern const u32 gFxPuffPairSmallStart[];
extern const u32 gFxPuffPairTinyStart[];

/* Each of these starts one point model at (x, y, z), see fx_obj_spawn. */
void spawn_fx_puff_pair_large(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_pair_large, 0x2080, 3, 0, 2, mirrored, mirrored, gFxPuffPairLargeStart,
                 2);
}

void spawn_fx_puff_pair_medium(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_pair_medium, 0x2080, 2, 0, 2, mirrored, mirrored, gFxPuffPairMediumStart,
                 2);
}

void spawn_fx_puff_pair_small(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_pair_small, 0x2080, 1, 0, 2, mirrored, mirrored, gFxPuffPairSmallStart,
                 2);
}

void spawn_fx_puff_pair_tiny(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, fx_puff_pair_tiny, 0x2080, 0, 0, 2, mirrored, mirrored, gFxPuffPairTinyStart, 2);
}

// One-point effect that grows: draws its sprite at the model's one point (8.8 fixed point
// offset from the object, mirrored when it faces left), and every frame the scale kept in
// obj->data grows by 0x40 (1/4) and becomes the sprite's X and Y scale.
void fx_white_disc_grow(struct PointModel *obj)
{
    u32 *data;
    struct Sprite *sprite;
    u32 size;

    // State: the size word in obj->data, followed by the point.
    data = obj->data;
    size = *data++;
    sprite = obj->sprite;
    MODEL_DRAW_ONE(obj, sprite, data);
    size += 0x40;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data = size;
}
