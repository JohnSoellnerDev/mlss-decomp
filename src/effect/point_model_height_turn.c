/* Points that change height, fall or drift, and turning zoom bursts. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_height_turn.h"
#include "globals.h"

// Single point drawn with a pulsing zoom (the sprite's width and height scale): obj->data holds the
// zoom and its step, then 1 x/y/z point. Each frame the zoom moves by the step; above 384 the step
// shrinks by 1, and once the step is negative the zoom never drops below 256.
void obj_pulse_zoom_point(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 zoom;
    s32 zoomStep;

    data = obj->data;
    zoom = *data++;
    zoomStep = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomStep;
    if (zoom > 384)
    {
        zoomStep--;
    }
    if (zoomStep < 0)
    {
        if (zoom <= 255)
        {
            zoom = 0x100;
        }
    }
    sprite->scaleX = zoom;
    sprite->scaleY = zoom;
    data = obj->data;
    *data++ = zoom;
    *data = zoomStep;
}

// Single point drawn with a growing zoom (the sprite's width and height scale): obj->data holds the
// zoom, then 1 x/y/z point (8.8 fixed, x mirrored when flags bit 7 is set). Each frame the zoom
// grows by 0x40.
void obj_grow_zoom_point(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 zoom;

    data = obj->data;
    zoom = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += 0x40;
    sprite->scaleX = zoom;
    sprite->scaleY = zoom;
    data = obj->data;
    *data = zoom;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 7/8 each
   frame), tipped over a quarter turn (64/256) around the x axis and then turned an eighth of a turn
   (32/256) around the z axis; state is 2 words in obj->data (scale, scale speed). */
void obj_turn_zoom4_5830(struct PointModel *obj)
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
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, 32);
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

// Single point whose height (8.8 fixed, negative is up) changes by a constant speed each frame,
// drawn at a fixed scale of 0x60 x 0xC0.
void obj_drift_y_60c0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 height;
    s32 speed;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    height = *data++;
    speed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    height += speed;
    sprite->scaleX = 96;
    sprite->scaleY = 192;
    data = obj->data;
    *data++ = height;
    *data = speed;
}

/*
 * Effect update: draws 1 piece at its offset from obj->data, raised by a height that grows by a
 * constant velocity every frame (mirrored in x if obj->flags bit 7 is set), at scale 0x30 x 0x60.
 * obj->data: height, velocity, then the piece's x, y, z (8.8). Like obj_drift_y_60c0.
 */
void obj_drift_y_3060(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 height;
    s32 velocity;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    height = *data++;
    velocity = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    height += velocity;
    sprite->scaleX = 48; /* scale x */
    sprite->scaleY = 96; /* scale y */
    data = obj->data;
    *data++ = height;
    *data = velocity;
}

// Effect update (same as obj_drift_y_60c0 with the sprite scale 0x18 x 0x30): draws one sprite piece at the
// object's position plus its 8.8 offset (x mirrored when flag 0x80 is set) raised by a drift that grows by a
// constant speed each frame. State in obj->data: the drift, its speed, then the piece's x, y, z.
void obj_drift_y_1830(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 drift;
    s32 driftSpeed;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    drift = *data++;
    driftSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += drift;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    drift += driftSpeed;
    sprite->scaleX = 24;
    sprite->scaleY = 48;
    data = obj->data;
    *data++ = drift;
    *data = driftSpeed;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set), pushed down by a fall distance whose
 * speed grows by a gravity of 0x40 each frame; scaled to 0x60 x 0xC0. State in
 * obj->data: fall distance, fall speed, then the sprite's offset (x, y, z).
 */
void obj_fall_y_60c0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 fall;
    s32 fallSpeed;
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
    fallSpeed += 0x40;
    sprite->scaleX = 96;
    sprite->scaleY = 192;
    data = obj->data;
    *data++ = fall;
    *data = fallSpeed;
}

/*
 * Effect update, as obj_fall_y_60c0 but scaled to 0x30 x 0x60: draws one sprite at its 8.8
 * fixed-point offset from the object (mirrored in X when flag 0x80 is set), pushed down by a fall
 * distance whose speed grows by a gravity of 0x40 each frame. State in obj->data: fall distance,
 * fall speed, then the sprite's offset (x, y, z).
 */
void obj_fall_y_3060(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 fall;
    s32 fallSpeed;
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
    fallSpeed += 0x40;
    sprite->scaleX = 48;
    sprite->scaleY = 96;
    data = obj->data;
    *data++ = fall;
    *data = fallSpeed;
}

/*
 * Effect update (same as obj_fall_y_60c0, scaled to 0x18 x 0x30): draws one
 * sprite at its 8.8 fixed-point offset from the object, pushed down by a fall
 * distance whose speed grows by a gravity of 0x40 each frame. State in
 * obj->data: fall distance, fall speed, then the sprite's offset (x, y, z).
 */
void obj_fall_y_1830(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 fall;
    s32 fallSpeed;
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
    fallSpeed += 0x40;
    sprite->scaleX = 24;
    sprite->scaleY = 48;
    data = obj->data;
    *data++ = fall;
    *data = fallSpeed;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis, with the sprites drawn at double size; state
   is 2 words in obj->data (scale, scale speed), followed by each piece's offset (x, y, z). */
void obj_tilt_zoom8_6128(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 8 - scaleSpeed) / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data++ = scale;
    *data = scaleSpeed;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis and then turned an eighth (32/256) in the
   screen plane, with the sprites drawn at double size; state is 2 words in obj->data (scale, scale
   speed), followed by each piece's offset (x, y, z). */
void obj_turn_zoom4_6310(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, 32);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data++ = scale;
    *data = scaleSpeed;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis, with the sprites drawn at double size; state
   is 2 words in obj->data (scale, scale speed), followed by each piece's offset (x, y, z). */
void obj_tilt_zoom8_6560(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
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
void obj_turn_zoom4_6748(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, 32);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    sprite->scaleX = 0x200;
    sprite->scaleY = 0x200;
    data = obj->data;
    *data++ = scale;
    *data = scaleSpeed;
}
