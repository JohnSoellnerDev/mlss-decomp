/* Bouncing zoom models and spinning scroll, offset and zoom-turn point models. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_bounce_turn.h"
#include "globals.h"

// Four-point object that bounces like a ball: each point is zoomed (8.8 fixed point), turned by the
// fixed table angles 40 (around the vertical axis) and 16 (tilt), lifted by the bounce height and
// drawn at the object (mirrored when flags bit 7 is set). Every frame gravity pulls the bounce
// down; each landing halves the zoom speed, weakens the rebound and slows the spin, whose angle
// goes into rec->unkC.
void zoom_bounce_94fc(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 zoom;
    s32 zoomVel;
    s32 bounceY;
    s32 bounceVel;
    s32 rebound;
    s32 spin;
    s32 spinSpeed;
    struct Sprite *sprite;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    bounceY = *data++;
    bounceVel = *data++;
    rebound = *data++;
    spin = *data++;
    spinSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 40);
        MODEL_ROTATE(y, z, 16);
        y += bounceY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    bounceY += bounceVel;
    bounceVel += 0x60; // gravity
    if (bounceY > 0)
    {
        // Landed: bounce back up, weaker each time.
        zoomVel = zoomVel / 2;
        bounceY = 0;
        rebound += 2;
        if (rebound > 0)
        {
            rebound = 0;
        }
        bounceVel = rebound << 8;
        spinSpeed -= 2;
        if (spinSpeed < 0)
        {
            spinSpeed = 0;
        }
    }
    spin += spinSpeed;
    sprite->rotation = (obj->mirrored ? -spin : spin) << 8;
    sprite->scaleX = 0x172;
    sprite->scaleY = 0x172;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomVel;
    *data++ = bounceY;
    *data++ = bounceVel;
    *data++ = rebound;
    *data++ = spin;
    *data = spinSpeed;
}

/* A four-point model that grows, falls and bounces while spinning. Its state is seven words
   in obj->data (scale, scale speed, bounce height and velocity, rebound, spin, spin speed),
   followed by the points. Each point is scaled, turned by two fixed angles (table index 40
   about the vertical axis, 16 about the horizontal one), dropped by the bounce, mirrored
   when flags bit 7 is set, and placed. Each bounce halves the growth, takes 2 off the rebound
   and the spin speed. */
void zoom_bounce_97bc(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 bounceY;
    s32 bounceVel;
    s32 rebound;
    s32 spin;
    s32 spinSpeed;
    struct Sprite *sprite;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    bounceY = *data++;
    bounceVel = *data++;
    rebound = *data++;
    spin = *data++;
    spinSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, 40);
        MODEL_ROTATE(y, z, 16);
        y += bounceY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    bounceY += bounceVel;
    bounceVel += 0x60; /* gravity */
    if (bounceY > 0)
    {
        /* hit the ground */
        scaleSpeed = scaleSpeed / 2;
        bounceY = 0;
        rebound += 2;
        if (rebound > 0)
        {
            rebound = 0;
        }
        bounceVel = rebound << 8;
        spinSpeed -= 2;
        if (spinSpeed < 0)
        {
            spinSpeed = 0;
        }
    }
    spin += spinSpeed;
    sprite->rotation = (obj->mirrored ? -spin : spin) << 8; /* rotation */
    sprite->scaleX = 0x172;
    sprite->scaleY = 0x172;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = bounceY;
    *data++ = bounceVel;
    *data++ = rebound;
    *data++ = spin;
    *data = spinSpeed;
}

/* Draws the object's spinning three-point shape and steps it on. The object data holds the height,
 * the yaw angle, then three points: each is scaled by 24, turned by the yaw around the vertical axis
 * and tilted by the fixed angle 12, then placed at the object's position with the camera offset. The
 * first point's OAM entries come from the record; the rest take the model context's free OAM list
 * (gModelCtx->oamCur), whose head is put back after the last point. Each call adds 0xB to the yaw and
 * takes 0x400 off the height. */
void spin_scroll_9a7c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    u32 *data;
    s32 height;
    s32 angle;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    height = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x = x * 3 << 3;
        y = y * 3 << 3;
        z = z * 3 << 3;
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        y += height;
        x = obj->x + x / 0x100;
        y = obj->y + y / 0x100;
        z = obj->z + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    height -= 0x400;
    angle += 0xB;
    data = obj->data;
    *data++ = height;
    *data = angle;
}

/*
 * Draws the 4 sprites of a ring that spins in place at a fixed height: obj->data holds the ring's
 * height and spin angle (256 to a turn). Each point is scaled by 24, turned in the screen plane by
 * the angle, tipped by a fixed 12/256 turn, raised by the height, offset by the object's position
 * and placed on screen through the camera. Each frame the angle advances by 11.
 */
void spin_scroll_9c94(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    u32 *data;
    s32 height;
    s32 angle;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    height = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x = x * 3 << 3;
        y = y * 3 << 3;
        z = z * 3 << 3;
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        y += height;
        x = obj->x + x / 0x100;
        y = obj->y + y / 0x100;
        z = obj->z + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    angle += 0xB;
    data = obj->data;
    *data++ = height;
    *data = angle;
}

/*
 * Draws 4 sprites on a ring that spins and drifts: obj->data holds an x and a y offset that move the
 * ring away from the object, the spin angle (256 to a turn), then 4 x/y/z points. Each point is
 * scaled by 24, turned in the screen plane by the angle, tipped by a fixed 12/256 turn, shifted by
 * the offset, offset by the object's position and placed on screen through the camera. Each frame
 * the offsets grow by 0x300 and the angle advances by 11.
 */
void spin_offset_9ea4(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    u32 *data;
    s32 offX;
    s32 offY;
    s32 angle;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    offX = *data++;
    offY = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x = x * 3 << 3;
        y = y * 3 << 3;
        z = z * 3 << 3;
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        x += offX;
        y += offY;
        x = obj->x + x / 0x100;
        y = obj->y + y / 0x100;
        z = obj->z + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    angle += 0xB;
    offX += 0x300;
    offY += 0x300;
    data = obj->data;
    *data++ = offX;
    *data++ = offY;
    *data = angle;
}

/*
 * Draws 4 sprites on a ring that spins and drifts: obj->data holds an x and a y offset that move the
 * ring away from the object, the spin angle (256 to a turn), then 4 x/y/z points. Each point is
 * scaled by 24, turned in the screen plane by the angle, tipped by a fixed 12/256 turn, shifted by
 * the offset, offset by the object's position and placed on screen through the camera. Each frame
 * the offsets drop by 0x300 and the angle advances by 11.
 */
void spin_offset_a0cc(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    u32 *data;
    s32 offX;
    s32 offY;
    s32 angle;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    offX = *data++;
    offY = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x = x * 3 << 3;
        y = y * 3 << 3;
        z = z * 3 << 3;
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        x += offX;
        y += offY;
        x = obj->x + x / 0x100;
        y = obj->y + y / 0x100;
        z = obj->z + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    angle += 0xB;
    offX -= 0x300;
    offY -= 0x300;
    data = obj->data;
    *data++ = offX;
    *data++ = offY;
    *data = angle;
}

/*
 * Draws the object's eight points turned 90 degrees about one axis and then tilted by about 115 degrees
 * (table angles 64 and 82), scaled by the zoom and shifted in x by `off`, and mirrored in x when flags
 * bit 7 is set. Then the zoom grows by zoom_step, which shrinks to 2/3 each frame, and off falls by 0x80.
 */
void zoom_turn_a2f8(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    s32 zoom;
    s32 zoomStep;
    s32 xOff;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    zoomStep = *data++;
    xOff = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 82);
        x += xOff;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomStep;
    zoomStep = (zoomStep * 2) / 3;
    xOff -= 0x80;
    sprite->scaleX = 0x160;
    sprite->scaleY = 0x160;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomStep;
    *data = xOff;
}

/* Zoom-turn object update. Each of the 8 points is scaled by the current zoom, tilted by the
 * two fixed table angles (64 and 82), moved by the object's position and placed as an OAM point.
 * Then the zoom grows by its velocity, the velocity decays and the x offset steps. */
void zoom_turn_a534(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    s32 zoom;
    s32 vel;
    s32 xOff;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    vel = *data++;
    xOff = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 82);
        x += xOff;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += vel;
    vel = (vel * 2) / 3;
    xOff -= 0x80;
    sprite->scaleX = 0x140;
    sprite->scaleY = 0x140;
    data = obj->data;
    *data++ = zoom;
    *data++ = vel;
    *data = xOff;
}
