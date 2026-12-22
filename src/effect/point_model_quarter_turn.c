/* Zoom bursts turned by a quarter turn, and rings of sprites that spin and shrink. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_quarter_turn.h"
#include "globals.h"

/* Effect update: draws 6 pieces that spread out (scale grows by a slowing speed), spin around the
   vertical axis, are tilted by a fixed angle (12/256) and fall with gravity; state is 5 words in obj->data. */
void obj_zoom_fall6_0a80(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 scale;
    s32 scaleSpeed;
    s32 yaw;
    s32 yOffset;
    s32 ySpeed;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    yaw = *data++;
    yOffset = *data++;
    ySpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 6; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 12);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed -= 0x14;
    yaw += 1;
    yOffset += ySpeed;
    ySpeed += 0x60;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = yaw;
    *data++ = yOffset;
    *data = ySpeed;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   are tipped over by a quarter turn (64/256) around the x axis, spin in the screen plane (around the
   z axis) and are drawn 16 px higher; state is 3 words in obj->data (scale, scale speed, spin). */
void obj_zoom_quarter_spin8_0d14(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    spin = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);
        y -= 0x1000;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    spin += 3;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data = spin;
}

/*
 * Draws a ring of 8 sprites facing the camera. obj->data holds the ring's scale, scale velocity
 * and spin angle, then 8 x/y/z points. Each point is scaled by scale/256, tipped a quarter turn
 * (64/256) about the x axis so the ring stands upright, spun about the view axis by the spin
 * angle, raised by 16 px, mirrored when the object is flipped, offset by the object's position
 * and placed on screen through the camera. Afterwards the scale springs: it grows by its
 * velocity, which is pulled back by 1/128 of the scale, and the ring spins on by 4.
 */
void obj_zoom_quarter_spin8_0f78(struct PointModel *obj)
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);
        y -= 0x1000;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleVel;
    scaleVel -= scale / 0x80;
    spin += 4;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/* Zoom burst at 8 model points: each frame the scale grows by its speed, which is pulled back
   by scale / 0x80; the points spin about the vertical axis, tilt towards the camera by a fixed
   angle (table index 12) and rise by the spin angle. */
void obj_zoom_tilt_rise8_11dc(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    spin = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += spin;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed -= scale / 0x80;
    spin += 4;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data = spin;
}

/* Effect update: draws 10 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped a quarter turn (64/256) around the x axis and lifted 16 pixels; state is 2 words in obj->data
   (scale, scale speed). */
void obj_zoom_quarter10_1440(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 scale;
    s32 scaleSpeed;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 10; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        y -= 0x1000;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    data = obj->data;
    *data++ = scale;
    *data = scaleSpeed;
}

/* Draws a ten-point sprite object that zooms and tilts. data[0] is its zoom (8.8 fixed point) and
 * data[1] the zoom's speed. Each point is scaled, rotated with the table entries at index 12 (the
 * tilt), lowered by 0x800, offset by the object's position and placed through the camera. Then the
 * zoom grows by its speed and the speed decays by an eighth. */
void obj_zoom_tilt10_1620(struct PointModel *self)
{
    register struct PointModel *obj asm("r6") = self;
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 speed;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    speed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 10; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += speed;
    speed = (speed * 7) / 8;
    data = obj->data;
    *data++ = zoom;
    *data = speed;
}

/*
 * Draws 8 sprites in a ring that spins and shrinks away. obj->data holds a scale, its shrink speed
 * and a spin angle (256 to a turn), then 8 x/y/z points. Each point is scaled by scale/256, tipped
 * a quarter turn so the ring lies flat, spun in the screen plane by the angle, lifted 16 pixels,
 * mirrored when the object is flipped, offset by the object's position and placed on screen
 * through the camera. Each frame the scale drops by the speed, which grows by 0x20, and the angle
 * advances by 3.
 */
void obj_zoom_quarter_spin8_1804(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 scale;
    s32 shrinkSpeed;
    s32 angle;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    shrinkSpeed = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, angle);
        y -= 0x1000;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale -= shrinkSpeed;
    shrinkSpeed += 0x20;
    angle += 3;
    data = obj->data;
    *data++ = scale;
    *data++ = shrinkSpeed;
    *data = angle;
}

// Eight-point object that shrinks ever faster while it turns: each point is zoomed (8.8 fixed point),
// turned around the vertical axis by `yaw` (a table angle), tilted by the fixed angle 12, shifted
// along y by the yaw itself and drawn at the object (mirrored when flags bit 7 is set). Every frame
// the zoom drops by a speed that grows by 0x20, and the yaw turns by 3.
void obj_zoom_tilt_rise8_1a5c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 shrinkVel;
    s32 yaw;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    shrinkVel = *data++;
    yaw = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 12);
        y += yaw;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom -= shrinkVel;
    shrinkVel += 0x20;
    yaw += 3;
    data = obj->data;
    *data++ = zoom;
    *data++ = shrinkVel;
    *data = yaw;
}
