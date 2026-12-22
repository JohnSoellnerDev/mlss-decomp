/* Single points and models that drift at a constant speed, fall or spin. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_drift_fixed.h"
#include "globals.h"

/* One point that drifts at a constant speed, drawn at 3/4 size (record x/y scale 0xC0, 8.8).
 * State is 4 words in obj->data (offset x, speed x, offset y, speed y), then the point's 3 offset
 * words; the offsets grow by their speeds every frame. */
void obj_drift_point_ceac(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    s32 velX;
    s32 velY;
    u32 oamTaken;
    s32 i;
    s32 offX;
    s32 offY;

    data = obj->data;
    offX = *data++;
    velX = *data++;
    offY = *data++;
    velY = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += offX;
        y += offY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    offX += velX;
    offY += velY;
    sprite->scaleX = 0xC0;
    sprite->scaleY = 0xC0;
    data = obj->data;
    *data++ = offX;
    *data++ = velX;
    *data++ = offY;
    *data = velY;
}

/*
 * Effect update: draws 1 piece that drifts at a constant speed, its sprite at 3/4 size (scale
 * 0xC0). The offset in x and y grows by its speed every frame; flags bit 7 mirrors it in x.
 * State is 4 words in obj->data (x offset, x speed, y offset, y speed), then 3 words (x, y, z)
 * for the piece.
 */
void obj_drift_point_cfe0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    s32 velX;
    s32 velY;
    u32 oamTaken;
    s32 i;
    s32 offX;
    s32 offY;

    data = obj->data;
    offX = *data++;
    velX = *data++;
    offY = *data++;
    velY = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += offX;
        y += offY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    offX += velX;
    offY += velY;
    sprite->scaleX = 0xC0;
    sprite->scaleY = 0xC0;
    data = obj->data;
    *data++ = offX;
    *data++ = velX;
    *data++ = offY;
    *data = velY;
}

/* One point that drifts at a constant speed, drawn at 3/4 size (record x/y scale 0xC0, 8.8).
 * State is 4 words in obj->data (offset x, speed x, offset y, speed y), then the point's 3 offset
 * words; the offsets grow by their speeds every frame. */
void obj_drift_point_d114(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    s32 velX;
    s32 velY;
    u32 oamTaken;
    s32 i;
    s32 offX;
    s32 offY;

    data = obj->data;
    offX = *data++;
    velX = *data++;
    offY = *data++;
    velY = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += offX;
        y += offY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    offX += velX;
    offY += velY;
    sprite->scaleX = 0xC0;
    sprite->scaleY = 0xC0;
    data = obj->data;
    *data++ = offX;
    *data++ = velX;
    *data++ = offY;
    *data = velY;
}

/*
 * Draws one sprite that drifts. obj->data holds a base x and its velocity, a base y and its
 * velocity, then one x/y/z point. The point is moved by the base, mirrored when the object faces
 * left, offset by the object's position and placed on screen through the camera at 3/4 scale. Each
 * frame the base moves by its velocity.
 */
void obj_drift_point_d248(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    s32 velX;
    s32 velY;
    u32 oamTaken;
    s32 i;
    s32 baseX;
    s32 baseY;

    data = obj->data;
    baseX = *data++;
    velX = *data++;
    baseY = *data++;
    velY = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += baseX;
        y += baseY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    baseX += velX;
    baseY += velY;
    sprite->scaleX = 0xC0; /* 3/4 scale */
    sprite->scaleY = 0xC0;
    data = obj->data;
    *data++ = baseX;
    *data++ = velX;
    *data++ = baseY;
    *data = velY;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when the
// object faces left), with a drift added to the x offset that grows by a fixed speed every frame. The sprite
// is drawn at 0xC0/256 scale. State in obj->data: the x drift, its speed, then the piece's x, y, z.
void obj_drift_x_point_d37c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    s32 driftSpeed;
    u32 oamTaken;
    s32 i;
    s32 driftX;

    data = obj->data;
    driftX = *data++;
    driftSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += driftX;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    driftX += driftSpeed;
    sprite->scaleX = 0xC0;
    sprite->scaleY = 0xC0;
    data = obj->data;
    *data++ = driftX;
    *data = driftSpeed;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// POINT1_OBJ_MIRRORED is set), at a constant sprite scale. State in obj->data: the sprite scale (8.8,
// used for x and y), then the piece's x, y, z.
void obj_sized_point_d494(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 spriteScale;

    data = obj->data;
    spriteScale = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    sprite->scaleX = spriteScale;
    sprite->scaleY = spriteScale;
    data = obj->data;
    *data = spriteScale;
}

/*
 * Draws a 5-part sprite model that falls while it grows and shrinks: obj->data holds the
 * zoom (8.8 fixed point), the shrink and its speed (the parts' scale is 0xA0 minus the
 * shrink), an X offset, a drop and its speed, then the 5 parts' (x, y, z) offsets. Each
 * offset is zoomed, tilted about the X axis by angle 12, shifted by the X offset and the
 * drop, mirrored in X if obj->mirrored, and placed as OAM at the object's position.
 * Each frame the zoom grows by 0x400, the drop speeds up by 0x60 and the shrink speed by 1.
 */
void obj_tilt_model5_d5a0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    s32 zoom;
    s32 drop;
    s32 shrink;
    s32 shrinkSpeed;
    s32 xOffset;
    s32 dropSpeed;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    xOffset = *data++;
    drop = *data++;
    dropSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        x = xOffset + x;
        y += drop;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += 0x400;
    drop += dropSpeed;
    dropSpeed += 0x60;
    shrink += shrinkSpeed;
    shrinkSpeed += 1;
    sprite->scaleX = 0xA0 - shrink;
    sprite->scaleY = 0xA0 - shrink;
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data++ = xOffset;
    *data++ = drop;
    *data = dropSpeed;
}

// Five-point object that grows and falls: each point is zoomed (8.8 fixed point), tilted by the
// fixed table angle 12, shifted by the x offset and the fall height and drawn at the object
// (mirrored when flags bit 7 is set). Every frame the zoom grows by 4.0, gravity speeds up the
// fall, and the record's size (0xA0 - shrink) shrinks ever faster. Same code as the function above.
void obj_tilt_model5_d798(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    s32 zoom;
    s32 fallY;
    s32 shrink;
    s32 shrinkSpeed;
    s32 offsetX;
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

/*
 * Effect update: four sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that shrinks ever faster, spun by a yaw angle that turns 8 steps a
 * frame, tilted by a fixed pitch (angle 12) and lifted by a Y offset that
 * rises 2 px a frame, then drawn around the object.
 */
void obj_spin_model4_d990(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 shrinkSpeed;
    s32 angle;
    s32 liftY;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    shrinkSpeed = *data++;
    angle = *data++;
    liftY = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        y += liftY;
        x = obj->x + x / 0x100;
        y = obj->y + y / 0x100;
        z = obj->z + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom -= shrinkSpeed;
    shrinkSpeed += 0x28;
    angle += 8;
    liftY -= 0x200;
    data = obj->data;
    *data++ = zoom;
    *data++ = shrinkSpeed;
    *data++ = angle;
    *data = liftY;
}

/*
 * Draws a growing burst of 8 sprites. obj->data holds the burst's scale, scale velocity and
 * angle, then 8 x/y/z points. Each point is scaled by scale/256, rotated about the vertical
 * axis by the angle, tilted by a fixed angle (12/256 of a turn), mirrored when the object is
 * flipped, offset by the object's position and placed on screen through the camera.
 * Afterwards the burst grows by its velocity (which decays by 7/8); the angle stays the same.
 */
void obj_zoom_model8_dbf0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleVel;
    s32 angle;
    struct Sprite *sprite;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleVel;
    scaleVel = (scaleVel * 7) / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = angle;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   POINT1_OBJ_MIRRORED is set), raised by 8 px, at a fixed 0x1C0/0x100 scale. obj->data holds only the
   piece's offset (x, y, z); nothing changes from frame to frame. */
void obj_fixed_point_de6c(struct PointModel *obj)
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
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    sprite->scaleX = 0x1C0;
    sprite->scaleY = 0x1C0;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset, raised by
// 8 px (x mirrored when flag 0x80 is set), at twice the normal size. obj->data holds only the
// piece's offset (x, y, z).
void obj_fixed_point_df7c(struct PointModel *obj)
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
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    sprite->scaleX = 0x200; /* 2x scale */
    sprite->scaleY = 0x200;
}

/*
 * Effect update: eight sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a decaying velocity (7/8 per frame), pitched by a fixed
 * angle 64 in the Y/Z plane, then spun in the X/Y plane by an angle that
 * advances by 3 every frame, and drawn around the object.
 */
void obj_perm_spin8_e08c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 zoomVel;
    s32 spin;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    spin = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);
        x = obj->x + x / 0x100;
        y = obj->y + y / 0x100;
        z = obj->z + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 7) / 8;
    spin += 3;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomVel;
    *data = spin;
}
