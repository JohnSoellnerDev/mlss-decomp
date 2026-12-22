/* Zoom models that fall, slide or drop, using fixed table angles. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_zoom_fall.h"
#include "globals.h"

/* Draws one frame of the zoom-and-slide model: the object's 8 points (its data holds the zoom, the zoom
   speed and the slide offset, each as 3 words) are scaled by zoom/0x100, turned 90 degrees, placed
   at the object's position and slid by `slide` along x, then drawn. The zoom then grows by its speed,
   which decays to 2/3 each frame, and the slide moves 0x80 back for the next frame. */
void obj_model8_zoom_xslide_a770(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    s32 zoom;
    s32 zoomVel;
    s32 slide;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    slide = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 82);
        x += slide;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 2) / 3;
    slide -= 0x80;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomVel;
    *data = slide;
}

/* One-point object that doesn't move: draws its single piece at the 24.8 fixed-point offset in
 * obj->data (3 words) from the object's position, mirrored in x when flags bit 7 is set, and sets
 * the record's size (unk4, unk6) to 0x160. */
void obj_point_static_oam_160_a99c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    sprite->scaleX = 0x160;
    sprite->scaleY = 0x160;
}

/* Zoom object update (same shape as zoom_turn_a534): the 8 points are scaled by the zoom, tilted by
 * table angles 64 and 82, moved by the object's position and placed as OAM points. Then the zoom
 * grows by its velocity, the velocity decays to 7/8 and the x offset steps. */
void obj_model8_zoom_vel7_oam_130_aaa0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 xOff;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;
    s32 zoom;
    s32 vel;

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
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += vel;
    vel = (vel * 7) / 8;
    xOff -= 0x80;
    sprite->scaleX = 0x130;
    sprite->scaleY = 0x130;
    data = obj->data;
    *data++ = zoom;
    *data++ = vel;
    *data = xOff;
}

/* Zoom object update (same shape as obj_model8_zoom_vel7_oam_130_aaa0): the 8 points are scaled by
 * the zoom, tilted by table angles 64 and 82, moved by the object's position and placed as OAM
 * points. Then the zoom grows by its velocity, the velocity decays to 7/8 and the x offset steps. */
void obj_model8_zoom_vel7_oam_130_acd8(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 xOff;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;
    s32 zoom;
    s32 vel;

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
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += vel;
    vel = (vel * 7) / 8;
    xOff -= 0x80;
    sprite->scaleX = 0x130;
    sprite->scaleY = 0x130;
    data = obj->data;
    *data++ = zoom;
    *data++ = vel;
    *data = xOff;
}

/*
 * Effect update: draws 5 pieces whose offsets are scaled by the zoom (8.8), tilted by a fixed
 * 12/256 turn around the x axis (y/z plane) and shifted by a common offset. The zoom grows by 4.0
 * every frame while the offset falls with gravity 0x60; state is 4 words in obj->data (zoom,
 * offset x, offset y, offset y speed), then 3 words per piece.
 */
void obj_model5_zoom_drop_af10(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    s32 zoom;
    s32 offsetX;
    s32 offsetY;
    s32 offsetYVel;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    offsetX = *data++;
    offsetY = *data++;
    offsetYVel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        x = offsetX + x;
        y += offsetY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += 0x400;
    offsetY += offsetYVel;
    offsetYVel += 0x60;
    data = obj->data;
    *data++ = zoom;
    *data++ = offsetX;
    *data++ = offsetY;
    *data = offsetYVel;
}

// Five-point object that grows and falls: each point is zoomed (8.8 fixed point), tilted by the
// fixed table angle 12, shifted by the x offset and the fall height and drawn at the object
// (mirrored when flags bit 7 is set). Every frame the zoom grows by 4.0, gravity speeds up the
// fall, and the record's size (0xA0 - shrink) shrinks ever faster.
void obj_model5_zoom_fall_oam_b0e0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    s32 zoom;
    s32 shrink;
    s32 shrinkSpeed;
    s32 offsetX;
    s32 fallY;
    s32 fallSpeed;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    // State: six data in obj->data, followed by the points.
    data = obj->data;
    zoom = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    offsetX = *data++;
    fallY = *data++;
    fallSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        x = offsetX + x;
        y += fallY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += 0x400;
    fallY += fallSpeed;
    fallSpeed += 0x60; // gravity
    shrink += shrinkSpeed;
    shrinkSpeed += 1;
    sprite->scaleX = 0xA0 - shrink;
    sprite->scaleY = 0xA0 - shrink;
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = offsetX;
    *data++ = fallY;
    *data = fallSpeed;
}

/* Places the eight points of an 8-point model at the object's position, scaled by
 * the zoom (a 0x100 = 1.0 fixed point), then rotates them by the two fixed angles
 * (cos/sin table index 64 and 96). Afterwards the zoom grows by its velocity and the
 * velocity decays by 9/10; both are kept in the object's data words. */
void obj_model8_zoom_vel9_b2d8(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 vel;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    vel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 96);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += vel;
    vel = (vel * 9) / 10;
    data = obj->data;
    *data++ = zoom;
    *data = vel;
}

/* Places the eight points of an 8-point model at the object's position, scaled by
 * the zoom (a 0x100 = 1.0 fixed point), then rotates them by the two fixed angles
 * (cos/sin table index 64 and 96). Afterwards the zoom grows by its velocity and the
 * velocity decays by 9/10; both are kept in the object's data words. */
void obj_model8_zoom_vel9_b4f0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 vel;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    vel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 96);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += vel;
    vel = (vel * 9) / 10;
    data = obj->data;
    *data++ = zoom;
    *data = vel;
}

/* Places the eight points of an 8-point model at the object's position, scaled by
 * the zoom (a 0x100 = 1.0 fixed point), then rotates them by the two fixed angles
 * (cos/sin table index 64 and 96). Afterwards the zoom grows by its velocity and the
 * velocity decays by 9/10; both are kept in the object's data words. */
void obj_model8_zoom_vel9_b708(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 vel;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    vel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 96);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += vel;
    vel = (vel * 9) / 10;
    data = obj->data;
    *data++ = zoom;
    *data = vel;
}

/*
 * Effect update: draws 2 pieces whose offsets are scaled by the zoom (8.8) and tilted by a fixed
 * 12/256 turn around the x axis (y/z plane). The zoom grows by its speed every frame and the speed
 * drops to 4/5; state is 2 words in obj->data (zoom, zoom speed), then 3 words per piece.
 */
void obj_tilt_zoom2_b920(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 zoomVel;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 4) / 5;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}
