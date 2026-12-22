/* Bouncing zoom points and spinning models that rise. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_bounce_rise.h"
#include "globals.h"

/*
 * Draws 1 sprite that bounces while it zooms. obj->data holds a scale, its per-frame step, a
 * height above the ground (negative is up), the falling velocity and a bounce counter (negative,
 * counting up to 0), then 1 x/y/z point. The point is scaled by scale/256, tilted by a fixed angle
 * (12/256 of a turn), raised by the height, mirrored when the object is flipped, offset by the
 * object's position and placed on screen through the camera. Afterwards the scale grows by its
 * step and the height falls under gravity (0x40 per frame); on landing the zoom step halves and
 * the sprite bounces back up with counter * 256, until the counter reaches 0.
 */
void obj_bounce_zoom_point_a(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 scale;
    s32 scaleStep;
    s32 height;
    s32 fallVel;
    s32 bounce;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    height = *data++;
    fallVel = *data++;
    bounce = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 12);
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleStep;
    height += fallVel;
    fallVel += 0x40;
    if (height > 0)
    {
        /* landed: bounce back up, a little less each time */
        scaleStep = scaleStep / 2;
        height = 0;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        fallVel = bounce << 8;
    }
    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = height;
    *data++ = fallVel;
    *data = bounce;
}

/* Bouncing effect: draws the sprite at one model point, zoomed and tilted by angle 12, at a height
 * that falls under gravity. Each time it lands it bounces back up a little less high and zooms half
 * as fast, until it comes to rest. */
void obj_bounce_zoom_point_b(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 scale;
    s32 scaleStep;
    s32 height;
    s32 fallVel;
    s32 bounce;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    height = *data++;
    fallVel = *data++;
    bounce = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 12);
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);

    scale += scaleStep;
    height += fallVel;
    fallVel += 0x40;
    /* landed (heights are negative upwards): bounce with the next, weaker speed */
    if (height > 0)
    {
        scaleStep = scaleStep / 2;
        height = 0;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        fallVel = bounce << 8;
    }

    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = height;
    *data++ = fallVel;
    *data = bounce;
}

/*
 * Draws 10 sprites that bounce while they zoom. obj->data holds a scale, its per-frame step, a
 * height above the ground (negative is up), the falling velocity and a bounce counter (negative,
 * counting up to 0), then 10 x/y/z points. Each point is scaled by scale/256, tilted by a fixed
 * angle (12/256 of a turn), raised by the height, mirrored when the object is flipped, offset by
 * the object's position and placed on screen through the camera. Afterwards the scale grows by its
 * step and the height falls under gravity (0x40 per frame); on landing the zoom step halves and
 * the sprites bounce back up with counter * 256, until the counter reaches 0.
 */
void obj_bounce_zoom_model10(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 scale;
    s32 scaleStep;
    s32 height;
    s32 fallVel;
    s32 bounce;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    height = *data++;
    fallVel = *data++;
    bounce = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 10; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 12);
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleStep;
    height += fallVel;
    fallVel += 0x40;
    if (height > 0)
    {
        /* landed: bounce back up, a little less each time */
        scaleStep = scaleStep / 2;
        height = 0;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        fallVel = bounce << 8;
    }
    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = height;
    *data++ = fallVel;
    *data = bounce;
}

// Single point that bounces: its height (8.8 fixed, negative is up) falls by the speed and the
// speed grows by gravity (0x40). On landing the height clamps to 0 and the bounce count rises
// towards 0; the next rebound speed is bounce << 8, so each bounce is weaker until it stops.
void obj_bounce_point_plain(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 oamTaken;
    s32 *data;
    s32 height;
    s32 speed;
    s32 bounce;
    u32 partCount;
    s32 i;

    data = obj->data;
    height = *data++;
    speed = *data++;
    bounce = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    height += speed;
    speed += 0x40;
    if (height > 0)
    {
        height = 0;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        speed = bounce << 8;
    }
    data = obj->data;
    *data++ = height;
    *data++ = speed;
    *data = bounce;
}

/* Effect update: draws 3 pieces that spread out (scale grows by a step that shrinks to 7/8 each frame),
   spin around the vertical axis (6/256 per frame), are tilted by a fixed angle (12/256) and rise by
   0x300 per frame; state is 4 words in obj->data. */
void obj_spin_rise_model3_fast(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleStep;
    s32 yaw;
    s32 yOffset;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    yaw = *data++;
    yOffset = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 3; i++)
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
    scale += scaleStep;
    scaleStep = (scaleStep * 7) / 8;
    yaw += 6;
    yOffset -= 0x300;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = yaw;
    *data = yOffset;
}

/* Effect update: draws 3 pieces that spread out (scale grows by a step that shrinks to 7/8 each frame),
   spin around the vertical axis (3/256 per frame), are tilted by a fixed angle (12/256) and rise by
   0x200 per frame; state is 4 words in obj->data. */
void obj_spin_rise_model3_a(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleStep;
    s32 yaw;
    s32 yOffset;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    yaw = *data++;
    yOffset = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 3; i++)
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
    scale += scaleStep;
    scaleStep = (scaleStep * 7) / 8;
    yaw += 3;
    yOffset -= 0x200;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = yaw;
    *data = yOffset;
}

// Three-point object that spins while it rises: each point is zoomed (8.8 fixed point), turned
// around the vertical axis by `yaw` (a table angle), tilted by the fixed angle 12, lifted and drawn
// at the object (mirrored when flags bit 7 is set). Every frame the zoom grows by a speed that
// shrinks to 7/8, the yaw turns by 3 and the object rises by 0x200.
void obj_spin_rise_model3_b(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 zoom;
    s32 zoomVel;
    s32 yaw;
    s32 lift;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    yaw = *data++;
    lift = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 3; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 12);
        y += lift;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 7) / 8;
    yaw += 3;
    lift -= 0x200;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomVel;
    *data++ = yaw;
    *data = lift;
}

/* Effect update (same as obj_spin_rise_model3_a): draws 3 pieces that spread out (scale grows by a step
   that shrinks to 7/8 each frame), spin around the vertical axis (3/256 per frame), are tilted by a fixed
   angle (12/256) and rise by 0x200 per frame; state is 4 words in obj->data. */
void obj_spin_rise_model3_c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleStep;
    s32 yaw;
    s32 yOffset;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    yaw = *data++;
    yOffset = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 3; i++)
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
    scale += scaleStep;
    scaleStep = (scaleStep * 7) / 8;
    yaw += 3;
    yOffset -= 0x200;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = yaw;
    *data = yOffset;
}

/* Effect update: draws 12 pieces that spread out (scale grows by a step that shrinks to 7/8 each frame),
   spin around the vertical axis (3/256 per frame), are tilted by a fixed angle (12/256) and rise by
   0x200 per frame; state is 4 words in obj->data. */
void obj_spin_rise_model12(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleStep;
    s32 yaw;
    s32 yOffset;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    yaw = *data++;
    yOffset = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 12; i++)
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
    scale += scaleStep;
    scaleStep = (scaleStep * 7) / 8;
    yaw += 3;
    yOffset -= 0x200;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = yaw;
    *data = yOffset;
}
