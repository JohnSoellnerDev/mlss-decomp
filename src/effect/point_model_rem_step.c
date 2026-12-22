/* Points and zoom models that shrink by a stepped remainder. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_rem_step.h"
#include "globals.h"

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 6/7 each frame),
   spin around the vertical axis (backwards, 4/256 a frame) and are tipped over a quarter turn
   (64/256) around the x axis, while each sprite shrinks by 6/256 a frame; state is 4 words in
   obj->data (scale, scale speed, spin, sprite scale). */
void obj_zoom_model4_turn_rem6_0f3c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    s32 spriteScale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    spin = *data++;
    spriteScale = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 6) / 7;
    spin -= 4;
    spriteScale -= 6;
    sprite->scaleX = spriteScale;
    sprite->scaleY = spriteScale;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = spin;
    *data = spriteScale;
}

/*
 * Effect update: four sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a velocity decaying to 6/7 each frame, rotated by a yaw
 * that turns 4 steps per frame and a fixed pitch (angle 64), then drawn around
 * the object (mirrored in X when flag 0x80 is set). The record's size fields
 * (unk4/unk6) shrink by 6 every frame.
 */
void obj_zoom_model4_turn_rem6_1190(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 zoom;
    s32 zoomVel;
    s32 yaw;
    s32 size;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    yaw = *data++;
    size = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 6) / 7;
    yaw -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomVel;
    *data++ = yaw;
    *data = size;
}

/*
 * Effect update: six sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a decaying step (2/3 per frame), rotated by a yaw of angle 0
 * and a pitch of angle 64 (laid flat), then drawn around the object (mirrored
 * in X when flag 0x80 is set). Same as obj_zoom_model6_flat_f760.
 */
void obj_zoom_model6_flat_13e4(struct PointModel *obj)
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
    for (i = 0; i < 6; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);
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

/* Effect update: draws one sprite at its offset (8.8 fixed point) from the object (mirrored
   in X when flag 0x80 is set) while it shrinks: the sprite scale drops by a speed that slows
   to 31/32 each frame; state is 2 words in obj->data (sprite scale, shrink speed) followed by
   the sprite's offset (x, y, z). */
void obj_point1_rem_step31_1618(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 spriteScale;
    s32 shrinkSpeed;

    data = obj->data;
    spriteScale = *data++;
    shrinkSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    spriteScale -= shrinkSpeed;
    shrinkSpeed = (shrinkSpeed * 31) / 32;
    sprite->scaleX = spriteScale;
    sprite->scaleY = spriteScale;
    data = obj->data;
    *data++ = spriteScale;
    *data = shrinkSpeed;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when flag
// 0x80 is set); the sprite's scale drops by a step that is damped to 15/16 each frame, so it eases to a stop.
// State in obj->data: scale, step, then the piece's x, y, z.
void obj_point1_rem_step15_1738(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 scale;
    s32 step;

    data = obj->data;
    scale = *data++;
    step = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale -= step;
    step = (step * 15) / 16;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scale;
    *data = step;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 6/7 each frame),
   spin around the vertical axis (backwards, 4/256 a frame) and are tipped over a quarter turn
   (64/256) around the x axis, while each sprite's scale drops by 6/256 a frame; state is 4 words in
   obj->data (scale, scale speed, spin, sprite scale). */
void obj_zoom_model4_turn_rem6_1858(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    s32 spriteScale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    spin = *data++;
    spriteScale = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 6) / 7;
    spin -= 4;
    spriteScale -= 6;
    sprite->scaleX = spriteScale;
    sprite->scaleY = spriteScale;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = spin;
    *data = spriteScale;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 6/7 each frame),
   spin around the vertical axis (backwards, 4/256 a frame) and are tipped over a quarter turn
   (64/256) around the x axis, while each sprite shrinks by 6/256 a frame; state is 4 words in
   obj->data (scale, scale speed, spin, sprite scale). */
void obj_zoom_model4_turn_rem6_1aac(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    s32 spriteScale;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    spin = *data++;
    spriteScale = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 6) / 7;
    spin -= 4;
    spriteScale -= 6;
    sprite->scaleX = spriteScale;
    sprite->scaleY = spriteScale;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = spin;
    *data = spriteScale;
}

/*
 * Effect update: eight sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a velocity decaying to 2/3 each frame, run through a yaw
 * of angle 0 (no turn) and a fixed pitch (angle 64), then drawn around the
 * object (mirrored in X when flag 0x80 is set).
 */
void obj_zoom_model8_flat_1d00(struct PointModel *obj)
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
        MODEL_ROTATE(z, x, 0);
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

/* Effect update: draws one piece at its offset from the object (mirrored when flags bit 7 is set)
   while its sprite shrinks by a speed that slows to 27/28 each frame; state is 2 words in
   obj->data (sprite scale, shrink speed), followed by the piece's offset (x, y, z). */
void obj_point1_rem_step27_1f34(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 *pointY;
    s32 spriteScale;
    s32 shrinkSpeed;

    data = obj->data;
    spriteScale = *data++;
    shrinkSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        pointY = &y;
        MODEL_READ_POINT(x, *pointY, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    spriteScale -= shrinkSpeed;
    shrinkSpeed = (shrinkSpeed * 27) / 28;
    sprite->scaleX = spriteScale;
    sprite->scaleY = spriteScale;
    data = obj->data;
    *data++ = spriteScale;
    *data = shrinkSpeed;
}

/* Effect update: draws one piece at its offset from the object (mirrored when flags bit 7 is set)
   while its sprite shrinks by a speed that slows to 21/22 each frame; state is 2 words in
   obj->data (sprite scale, shrink speed), followed by the piece's offset (x, y, z). */
void obj_point1_rem_step21_2058(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 *pointY;
    s32 spriteScale;
    s32 shrinkSpeed;

    data = obj->data;
    spriteScale = *data++;
    shrinkSpeed = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        pointY = &y;
        MODEL_READ_POINT(x, *pointY, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    spriteScale -= shrinkSpeed;
    shrinkSpeed = (shrinkSpeed * 21) / 22;
    sprite->scaleX = spriteScale;
    sprite->scaleY = spriteScale;
    data = obj->data;
    *data++ = spriteScale;
    *data = shrinkSpeed;
}
