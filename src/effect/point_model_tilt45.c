/* Points and zoom models turned 45 degrees and tilted. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_tilt45.h"
#include "globals.h"

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and grows (or shrinks) the sprite's scale by a constant step each frame.
   obj->data holds the step, the current scale, then the piece's offset (x, y, z). */
void obj_point1_sum_4918(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scaleStep = *data++;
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
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and grows (or shrinks) the sprite's scale by a constant step each frame.
   obj->data holds the step, the current scale, then the piece's offset (x, y, z). */
void obj_point1_sum_4a28(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scaleStep = *data++;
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
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/*
 * Effect update: six sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a decaying velocity (2/3 per frame), rotated by a fixed
 * yaw (angle 32) and pitch (angle 64), then drawn around the object
 * (mirrored in X when flag 0x80 is set).
 */
void obj_zoom_model6_tilt45_4b38(struct PointModel *obj)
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
    for (i = 0; i < 6; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}

/*
 * Effect update: eight sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a velocity decaying to 2/3 each frame, rotated by a fixed
 * yaw (angle 32, 45 degrees) and pitch (angle 64), then drawn around the
 * object (mirrored in X when flag 0x80 is set).
 */
void obj_zoom_model8_tilt45_4d74(struct PointModel *obj)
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
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}

/*
 * Effect update: eight sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a velocity decaying to 2/3 each frame, rotated by a fixed
 * yaw (angle 32, 45 degrees) and pitch (angle 64), then drawn around the
 * object (mirrored in X when flag 0x80 is set). Same code as
 * obj_zoom_model8_tilt45_4d74.
 */
void obj_zoom_model8_tilt45_4fb0(struct PointModel *obj)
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
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomVel;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and grows (or shrinks) the sprite's scale by a constant step each frame.
   obj->data holds the step, the current scale, then the piece's offset (x, y, z). */
void obj_point1_sum_51ec(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scaleStep = *data++;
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
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set) and grows its scale by a constant speed
 * every frame. State in obj->data: the scale speed, the scale, then the offset (x, y, z).
 */
void obj_point1_sum_52fc(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 scaleSpeed;
    u32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scaleSpeed = *data++;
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
    scale += scaleSpeed;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleSpeed;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and grows (or shrinks) the sprite's scale by a constant step each frame.
   obj->data holds the step, the current scale, then the piece's offset (x, y, z). */
void obj_point1_sum_540c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scaleStep = *data++;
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
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and grows (or shrinks) the sprite's scale by a constant step each frame.
   obj->data holds the step, the current scale, then the piece's offset (x, y, z). */
void obj_point1_sum_551c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scaleStep = *data++;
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
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set) and grows its scale by a constant speed
 * every frame. State in obj->data: the scale speed, the scale, then the offset (x, y, z).
 */
void obj_point1_sum_562c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 scaleSpeed;
    u32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scaleSpeed = *data++;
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
    scale += scaleSpeed;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleSpeed;
    *data = scale;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set) and changes its scale by a fixed step
 * every frame. State in obj->data: the scale step, the scale, then the offset
 * (x, y, z).
 */
void obj_point1_sum_573c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scaleStep = *data++;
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
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and grows (or shrinks) the sprite's scale by a constant step each frame.
   obj->data holds the step, the current scale, then the piece's offset (x, y, z). */
void obj_point1_sum_584c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 scaleStep;
    u32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scaleStep = *data++;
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
    scale += scaleStep;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scaleStep;
    *data = scale;
}

/*
 * Draws the object's eight points: each is turned 45 degrees about the vertical axis, tilted 22.5
 * degrees, scaled by the zoom, and mirrored in x when flags bit 7 is set. Then the zoom grows by
 * zoom_step, which shrinks to 2/3 each frame.
 */
void obj_zoom_model8_tilt22_595c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    struct Sprite *sprite;
    s32 zoom;
    s32 zoomStep;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    zoomStep = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 16);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomStep;
    zoomStep = (zoomStep * 2) / 3;
    data = obj->data;
    *data++ = zoom;
    *data = zoomStep;
}

/*
 * Draws the object's one point (an offset in 1/256 pixels from its position, mirrored when
 * flags bit 7 flips it), then grows it: data[1] (the scale) gains data[0] (the growth rate),
 * which shrinks to 6/7 each frame. The record's x scale gets the new scale, its y scale a third.
 */
void obj_point1_decay_5ba4(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    s32 growth;
    s32 scale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    growth = *data++;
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
    scale += growth;
    growth = growth * 6 / 7;
    sprite->scaleX = scale;
    sprite->scaleY = scale / 3;
    data = obj->data;
    *data++ = growth;
    *data = scale;
}
