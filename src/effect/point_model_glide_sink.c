/* Gliding, sinking and falling-accelerating points, with spinning zoom bursts. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_glide_sink.h"
#include "globals.h"

// Zoom and tilt: draws the sprite at the 4 model points, turned by the object's yaw and tilted
// back by a fixed angle. The zoom grows each frame while its speed decays.
void obj_zoom_tilt4_f6dc(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 zoom;
    s32 zoomSpeed;
    s32 yaw;
    struct Sprite *sprite;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    zoomSpeed = *data++;
    yaw = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomSpeed;
    *data = yaw;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset, shifted
// along x by a glide offset (the whole x offset is mirrored when flag 0x80 is set). The glide
// offset grows by a constant speed each frame. State in obj->data: the glide offset, its speed,
// then the piece's x, y, z.
void obj_glide_x_f958(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 glide;
    u32 speed;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    glide = *data++;
    speed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += glide;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    glide += speed;
    data = obj->data;
    *data++ = glide;
    *data = speed;
}

// One-point effect that shrinks: draws its sprite at the model's one point (8.8 fixed point
// offset from the object, mirrored when it faces left), and every frame the scale kept in
// obj->data drops by 0x20 (1/8) and becomes the sprite's X and Y scale.
void obj_sink_oam_fa68(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    // State: the scale word in obj->data, followed by the point.
    data = obj->data;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale -= 0x20;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data = scale;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored
// when the object is mirrored), then grows the sprite's scale by 4/256 each frame. State in
// obj->data: the scale, then the piece's x, y, z.
void obj_rise_oam_fb70(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += 4;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data = scale;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// POINT1_OBJ_MIRRORED is set), pushed down by a fall distance that grows with a speed accelerating by
// half a pixel (0x80) per frame. State in obj->data: the fall distance, its speed, then the piece's x, y, z.
void obj_fall_accel_fc78(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 fall;
    u32 fallSpeed;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    fall = *data++;
    fallSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += fall;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    fall += fallSpeed;
    fallSpeed += 0x80;
    data = obj->data;
    *data++ = fall;
    *data = fallSpeed;
}

/* FallObj.flags: the object faces left, so x offsets are mirrored. */
#define FALL_OBJ_MIRRORED 0x80

/*
 * Draws a sprite falling ever faster. obj->data holds a y offset, the fall speed and one x/y/z
 * point (24.8 fixed point): the point, shifted by the y offset, mirrored when the object is flipped
 * and offset by the object's position, is placed on screen through the camera. Afterwards the
 * y offset grows by the speed and the speed by 0x80 (half a pixel per frame).
 */
void obj_fall_accel_fd84(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 yOffset;
    s32 speed;
    u32 partCount;
    s32 i;
    u32 oamTaken;

    data = obj->data;
    yOffset = *data++;
    speed = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    yOffset += speed;
    speed += 0x80;
    data = obj->data;
    *data++ = yOffset;
    *data = speed;
}

/*
 * Draws a sprite drifting sideways ever faster. obj->data holds a y offset, the drift speed and
 * one x/y/z point (24.8 fixed point): the point, shifted by the y offset, mirrored when the
 * object is flipped and offset by the object's position, is placed on screen through the camera.
 * Afterwards the drift speed grows by 8 and goes to rec->unkC as x speed (negated when flipped).
 */
void obj_rec_x_drift_fe90(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 drift;
    s32 yOffset;

    data = obj->data;
    yOffset = *data++;
    drift = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    drift += 8;
    sprite->rotation = (obj->mirrored ? -drift : drift) << 8;
    data = obj->data;
    *data++ = yOffset;
    *data = drift;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// FALL_OBJ_MIRRORED is set), pushed down by a fall distance that grows with a speed accelerating by
// half a pixel (0x80) per frame. State in obj->data: the fall distance, its speed, then the piece's x, y, z.
void obj_fall_accel_ffc0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 fall;
    s32 fallSpeed;
    u32 partCount;
    s32 i;
    u32 oamTaken;

    data = obj->data;
    fall = *data++;
    fallSpeed = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += fall;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    fall += fallSpeed;
    fallSpeed += 0x80;
    data = obj->data;
    *data++ = fall;
    *data = fallSpeed;
}

/*
 * Same as obj_fall_accel_fd84: draws a sprite falling ever faster. obj->data holds a y offset,
 * the fall speed and one x/y/z point (24.8 fixed point): the point, shifted by the y offset,
 * mirrored when the object is flipped and offset by the object's position, is placed on screen
 * through the camera. Afterwards the y offset grows by the speed and the speed by 0x80.
 */
void obj_fall_accel_00cc(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 yOffset;
    s32 speed;
    u32 partCount;
    s32 i;
    u32 oamTaken;

    data = obj->data;
    yOffset = *data++;
    speed = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    yOffset += speed;
    speed += 0x80;
    data = obj->data;
    *data++ = yOffset;
    *data = speed;
}

/*
 * Same as obj_rec_x_drift_fe90: draws a sprite drifting sideways ever faster. obj->data holds a
 * y offset, the drift speed and one x/y/z point (24.8 fixed point): the point, shifted by the
 * y offset, mirrored when the object is flipped and offset by the object's position, is placed
 * on screen through the camera. Afterwards the drift speed grows by 8 and goes to rec->unkC as
 * x speed (negated when flipped).
 */
void obj_rec_x_drift_01d8(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 drift;
    s32 yOffset;

    data = obj->data;
    yOffset = *data++;
    drift = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    drift += 8;
    sprite->rotation = (obj->mirrored ? -drift : drift) << 8;
    data = obj->data;
    *data++ = yOffset;
    *data = drift;
}

/*
 * Draws a spinning burst of 8 sprites. obj->data holds the burst's scale, scale velocity and
 * spin angle, then 8 x/y/z points. Each point is scaled by scale/256, rotated about the
 * vertical axis by the spin angle, tilted by a fixed angle (12/256 of a turn), raised by 8 px,
 * mirrored when the object is flipped, offset by the object's position and placed on screen
 * through the camera. Afterwards the burst grows by its velocity (which decays by 7/8) and spins on.
 */
void obj_zoom_spin8_0308(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 scale;
    s32 scaleVel;
    s32 spin;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    spin = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleVel;
    scaleVel = (scaleVel * 7) / 8;
    spin += 0x12;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/*
 * Draws a spinning burst of 8 sprites. obj->data holds the burst's scale, scale velocity and
 * spin angle, then 8 x/y/z points. Each point is scaled by scale/256, rotated about the
 * vertical axis by the spin angle, tilted by a fixed angle (12/256 of a turn), mirrored when
 * the object is flipped, offset by the object's position and placed on screen through the
 * camera. Afterwards the burst grows by its velocity (which decays by 7/8) and spins on.
 */
void obj_zoom_spin8_0578(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleVel;
    s32 spin;
    struct Sprite *sprite;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    spin = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleVel;
    scaleVel = (scaleVel * 7) / 8;
    spin += 0x12;
    sprite->scaleX = 0x180;
    sprite->scaleY = 0x180;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   spin around the vertical axis, are tilted by a fixed angle (12/256) and drawn 8 px higher;
   state is 3 words in obj->data (scale, scale speed, yaw). */
void obj_zoom_spin8_07fc(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 yaw;
    struct Sprite *sprite;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    yaw = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    yaw += 0x12;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data = yaw;
}
