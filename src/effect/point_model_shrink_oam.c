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
void obj_point_shrink_5b20(struct PointModel *obj)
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
void obj_point_shrink140_5c34(struct PointModel *obj)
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
void obj_point_shrink180_5d48(struct PointModel *obj)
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
void obj_point_shrink1c0_5e5c(struct PointModel *obj)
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
void obj_zoom_spin5_size100_5f70(struct PointModel *obj)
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
void obj_zoom_spin5_size1c0_6260(struct PointModel *obj)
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
void obj_zoom_spin5_size200_6550(struct PointModel *obj)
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

extern const u32 gStartDataObjZoomSpin4Size1806b24[];
extern const u32 gStartDataObjZoomSpin56e14[];
extern const u32 gStartDataObjZoomSpin57104[];
extern const u32 gStartDataObjZoomSpin5736c[];
extern const u32 gStartDataObjZoomSpin675d4[];
extern const u32 gStartObjZoomGrow23d00[];
extern const u32 gStartObjZoomSpin43a98[];
extern const u32 gStartObjZoomSpin455d0[];
extern const u32 gStartObjZoomSpin544b8[];
extern const u32 gStartObjZoomSpin54794[];
extern const u32 gStartObjZoomSpin5Size1005f70[];
extern const u32 gStartObjZoomSpin5Size140683c[];
extern const u32 gStartObjZoomSpin5Size1c06260[];
extern const u32 gStartObjZoomSpin5Size2006550[];
extern const u32 gStartObjZoomSpin64a70[];
extern const u32 gStartObjZoomTilt542d8[];
extern const u32 gStartObjZoomTilt658c0[];
extern const u32 gPointShrinkStartData[];
extern const u32 gPointShrinkPieceData[];
extern const u32 gPointFixedStartData[];
extern const u32 gPointFixed3fdStartData[];
extern const u32 gPointFixedStartEntryB[];
extern const u32 gPointFixedStartEntryA[];
extern const u32 gPointShrinkStartEntryD[];
extern const u32 gPointShrinkStartEntryC[];
extern const u32 gPointShrinkStartEntryB[];
extern const u32 gPointShrinkMidStartEntry[];
extern const u32 gPointShrinkFastStartEntry[];
extern const u32 gPointFixedSpinStartEntry[];
extern const u32 gPointShrinkWideStartEntry[];
extern const u32 gPointShrinkSlowStartEntry[];
extern const u32 gPointShrink140StartEntry[];
extern const u32 gPointShrink180StartEntryB[];
extern const u32 gPointShrink1c0StartEntry[];

// Effect update: five sprite pieces spin about the vertical axis, tilt and turn in 3D, and are drawn around
// the object's position (mirrored in x when obj->mirrored is set). The effect zooms out from a 1.25x size:
// its scale and shrink step grow each frame and its angle keeps spinning. obj->data holds, in order, scale,
// scaleSpeed, shrink, shrinkSpeed and spin, then the five pieces' offsets (x, y, z).
void obj_zoom_spin5_size140_683c(struct PointModel *obj)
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

void obj_zoom_spin4_size180_6b24(struct PointModel *obj)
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
void obj_zoom_spin5_6e14(struct PointModel *obj)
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
void obj_zoom_spin5_7104(struct PointModel *obj)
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
 * Draws a spinning burst of 5 sprites, the same way as obj_zoom_spin5_7104 (a second copy the
 * game keeps for another effect). obj->data holds the burst's scale, scale velocity and spin
 * angle, then 5 x/y/z points. Each point is scaled by scale/256, rotated about the vertical axis
 * by the spin angle, tilted by a fixed angle (32/256 of a turn), raised by 8 px, mirrored when
 * the object is flipped, offset by the object's position and placed on screen through the
 * camera. Afterwards the burst grows by its velocity (which decays by 3/4) and spins on.
 */
void obj_zoom_spin5_736c(struct PointModel *obj)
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
void obj_zoom_spin6_75d4(struct PointModel *obj)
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
void spawn_obj_zoom_spin6_75d4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin6_75d4, 0x2080, 3, 0, 6, mirrored, mirrored,
                 gStartDataObjZoomSpin675d4, 3);
}

void spawn_obj_zoom_spin5_736c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_736c, 0x2080, 2, 0, 5, mirrored, mirrored,
                 gStartDataObjZoomSpin5736c, 3);
}

void spawn_obj_zoom_spin5_7104(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_7104, 0x2080, 1, 0, 5, mirrored, mirrored,
                 gStartDataObjZoomSpin57104, 3);
}

void spawn_obj_zoom_spin5_6e14(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_6e14, 0x2080, 1, 0, 5, mirrored, mirrored,
                 gStartDataObjZoomSpin56e14, 5);
}

void spawn_obj_zoom_spin4_size180_6b24(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin4_size180_6b24, 0x2080, 1, 0, 4, mirrored, mirrored,
                 gStartDataObjZoomSpin4Size1806b24, 5);
}

void spawn_obj_zoom_spin5_size140_683c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_size140_683c, 0x2080, 1, 0, 5, mirrored, mirrored,
                 gStartObjZoomSpin5Size140683c, 5);
}

void spawn_obj_zoom_spin5_size200_6550(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_size200_6550, 0x207d, 7, 0, 5, mirrored, mirrored,
                 gStartObjZoomSpin5Size2006550, 5);
}

void spawn_obj_zoom_spin5_size1c0_6260(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_size1c0_6260, 0x207d, 7, 0, 5, mirrored, mirrored,
                 gStartObjZoomSpin5Size1c06260, 5);
}

void spawn_obj_zoom_spin5_size100_5f70(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_size100_5f70, 0x207d, 2, 0, 5, mirrored, mirrored,
                 gStartObjZoomSpin5Size1005f70, 5);
}

void spawn_obj_point_shrink1c0_5e5c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink1c0_5e5c, 0x2080, 0, 0, 1, mirrored, mirrored,
                 gPointShrink1c0StartEntry, 1);
}

void spawn_obj_point_shrink180_5d48(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink180_5d48, 0x2080, 0, 0, 1, mirrored, mirrored,
                 gPointShrink180StartEntryB, 1);
}

void spawn_obj_point_shrink140_5c34(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink140_5c34, 0x2080, 0, 0, 1, mirrored, mirrored,
                 gPointShrink140StartEntry, 1);
}

void spawn_obj_point_shrink_5b20(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink_5b20, 0x2080, 0, 0, 1, mirrored, mirrored,
                 gPointShrinkSlowStartEntry, 1);
}

void spawn_obj_zoom_tilt6_58c0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_tilt6_58c0, 0x2080, 5, 0, 6, mirrored, mirrored, gStartObjZoomTilt658c0,
                 3);
}

void spawn_obj_zoom_spin4_55d0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin4_55d0, 0x2080, 2, 0, 4, mirrored, mirrored, gStartObjZoomSpin455d0,
                 5);
}

void spawn_obj_point_shrink_wide_54b8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink_wide_54b8, 0x207d, 9, 0, 1, mirrored, mirrored,
                 gPointShrinkWideStartEntry, 1);
}

void spawn_obj_point_fixed_53c4(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_fixed_53c4, 0x207c, 9, 0, 1, mirrored, mirrored, NULL, 0);
}

void spawn_obj_point_shrink200_52b0(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink200_52b0, 0x207f, 1, 0, 1, mirrored, mirrored,
                 gPointFixedSpinStartEntry, 1);
}

void spawn_obj_point_shrink200_519c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink200_519c, 0x207e, 1, 0, 1, mirrored, 0,
                 gPointShrinkFastStartEntry, 1);
}

void spawn_obj_point_shrink180_5088(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink180_5088, 0x207f, 1, 0, 1, mirrored, mirrored,
                 gPointShrinkMidStartEntry, 1);
}

void spawn_obj_point_shrink180_4f74(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink180_4f74, 0x207f, 1, 0, 1, mirrored, 0, gPointShrinkStartEntryB,
                 1);
}

void spawn_obj_point_shrink_4e60(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink_4e60, 0x207f, 1, 0, 1, mirrored, mirrored,
                 gPointShrinkStartEntryC, 1);
}

void spawn_obj_point_shrink_4d4c(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink_4d4c, 0x207f, 1, 0, 1, mirrored, 0, gPointShrinkStartEntryD, 1);
}

void spawn_obj_zoom_spin6_4a70(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1d, obj_zoom_spin6_4a70, 0x207d, 7, 0, 6, mirrored, mirrored,
                 gStartObjZoomSpin64a70, 5);
}

void spawn_obj_zoom_spin5_4794(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x1f, obj_zoom_spin5_4794, 0x207d, 7, 0, 5, mirrored, mirrored,
                 gStartObjZoomSpin54794, 5);
}

void spawn_obj_zoom_spin5_44b8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0x19, obj_zoom_spin5_44b8, 0x207d, 7, 0, 5, mirrored, mirrored,
                 gStartObjZoomSpin544b8, 5);
}

void spawn_obj_zoom_tilt5_42d8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_tilt5_42d8, 0x2080, 2, 0, 5, mirrored, mirrored, gStartObjZoomTilt542d8,
                 2);
}

void spawn_obj_point_fixed_41d8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_fixed_41d8, 0x208e, 1, 0, 1, mirrored, mirrored,
                 gPointFixedStartEntryA, 1);
}

void spawn_obj_point_fixed_40d8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_fixed_40d8, 0x207f, 2, 0, 1, mirrored, mirrored,
                 gPointFixedStartEntryB, 1);
}

void spawn_obj_point_fixed_3fd8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_fixed_3fd8, 0x207f, 2, 0, 1, mirrored, 0, gPointFixed3fdStartData, 1);
}

void spawn_obj_point_fixed_3ed8(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_fixed_3ed8, 0x2092, 0, 0, 1, mirrored, mirrored, gPointFixedStartData,
                 1);
}

void spawn_obj_zoom_grow2_3d00(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_grow2_3d00, 0x207c, 12, 0, 2, mirrored, mirrored,
                 gStartObjZoomGrow23d00, 2);
}

void spawn_obj_zoom_spin4_3a98(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin4_3a98, 0x207d, 10, 0, 4, mirrored, mirrored,
                 gStartObjZoomSpin43a98, 3);
}

void spawn_obj_point_shrink180_3978(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink180_3978, 0x207d, 0, 0, 1, mirrored, mirrored,
                 gPointShrinkPieceData, 2);
}

void spawn_obj_point_shrink180_3858(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink180_3858, 0x207d, 0, 0, 1, mirrored, 0, gPointShrinkStartData,
                 2);
}

extern const u32 gStartObjZoomGrow23678[];
extern const u32 gStartObjZoomGrow23494[];
extern const u32 gStartSpriteListDrawCopy[];
extern const u32 gStartSpriteListDraw[];

/* Each of these starts one point model at (x, y, z), see fx_obj_spawn. */
void spawn_obj_zoom_grow2_3678(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_grow2_3678, 0x2080, 3, 0, 2, mirrored, mirrored, gStartObjZoomGrow23678,
                 2);
}

void spawn_obj_zoom_grow2_3494(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_grow2_3494, 0x2080, 2, 0, 2, mirrored, mirrored, gStartObjZoomGrow23494,
                 2);
}

void spawn_sprite_list_draw_copy(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, sprite_list_draw_copy, 0x2080, 1, 0, 2, mirrored, mirrored,
                 gStartSpriteListDrawCopy, 2);
}

void spawn_sprite_list_draw(u32 x, u32 y, u32 z, u32 mirrored)
{
    fx_obj_spawn(x, y, z, 0, sprite_list_draw, 0x2080, 0, 0, 2, mirrored, mirrored, gStartSpriteListDraw, 2);
}

// One-point effect that grows: draws its sprite at the model's one point (8.8 fixed point
// offset from the object, mirrored when it faces left), and every frame the scale kept in
// obj->data grows by 0x40 (1/4) and becomes the sprite's X and Y scale.
void obj_point_grow_814c(struct PointModel *obj)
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
