/* Turning zoom models, flat zoom models and single points that zoom in steps. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_turn_rem6.h"
#include "globals.h"

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object (mirrored in X
 * when flag 0x80 is set) and shrinks it: the scale (rec->unk4/unk6, 0x100 = 1.0) drops by a step
 * that eases off to 31/32 of itself each frame. State in obj->data: scale, step, then the
 * sprite's offset (x, y, z).
 */
void obj_point1_zoom_step31_ead4(struct PointModel *obj)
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
    step = (step * 31) / 32;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scale;
    *data = step;
}

/* Effect update: draws 5 pieces that spread out (scale grows by a speed that slows to 6/7 each frame),
   spin around the vertical axis (backwards, 4/256 a frame) and are tipped over a quarter turn
   (64/256) around the x axis, while each sprite shrinks by 6/256 a frame; state is 4 words in
   obj->data (scale, scale speed, spin, sprite scale). */
void obj_zoom_model5_turn_rem6_ebf4(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    s32 spriteScale;
    struct Sprite *sprite;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    spin = *data++;
    spriteScale = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 5; i++)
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

/* Effect update: draws 2 pieces that spread out (scale grows by a speed that slows to 2/3 each
   frame), turned by angle 0 around the vertical axis and tipped over a quarter turn (64/256)
   around the x axis so they lie flat; state is 2 words in obj->data (scale, scale speed),
   followed by each piece's offset (x, y, z). */
void obj_zoom_model2_flat_ee48(struct PointModel *obj)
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
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 2) / 3;
    data = obj->data;
    *data++ = scale;
    *data = scaleSpeed;
}

/* Effect update: draws 6 pieces that spread out (scale grows by a speed that slows to 6/7 each frame),
   spin around the vertical axis (backwards, 4/256 a frame) and are tipped over a quarter turn
   (64/256) around the x axis, while each sprite's scale drops by 6/256 a frame; state is 4 words in
   obj->data (scale, scale speed, spin, sprite scale). */
void obj_zoom_model6_turn_rem6_f07c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    s32 spriteScale;
    struct Sprite *sprite;
    u32 *data;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    spin = *data++;
    spriteScale = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    /* each i: its offset (x, y, z) follows the data words */
    for (i = 0; i < 6; i++)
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
 * zoom that grows by a velocity decaying to 2/3 each frame, rotated by a fixed
 * yaw (angle 32, 45 degrees) and pitch (angle 64), then drawn around the
 * object (mirrored in X when flag 0x80 is set).
 */
void obj_zoom_model4_turn45_f2d0(struct PointModel *obj)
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
    for (i = 0; i < 4; i++)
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

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 6/7 each frame),
   spin around the vertical axis (backwards, 4/256 a frame) and are tipped over a quarter turn
   (64/256) around the x axis, while each sprite shrinks by 6/256 a frame; state is 4 words in
   obj->data (scale, scale speed, spin, sprite scale). */
void obj_zoom_model8_turn_rem6_f50c(struct PointModel *obj)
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
    for (i = 0; i < 8; i++)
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
 * Effect update: six sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a decaying step (2/3 per frame), rotated by a yaw of angle 0
 * and a pitch of angle 64 (laid flat), then drawn around the object (mirrored
 * in X when flag 0x80 is set).
 */
void obj_zoom_model6_flat_f760(struct PointModel *obj)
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

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set) and shrinks its scale by a step that
 * slows to 31/32 each frame. State in obj->data: scale, scale step, then the
 * sprite's offset (x, y, z).
 */
void obj_point1_zoom_step31_f994(struct PointModel *obj)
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
    zoom -= zoomStep;
    zoomStep = (zoomStep * 31) / 32;
    sprite->scaleX = zoom;
    sprite->scaleY = zoom;
    data = obj->data;
    *data++ = zoom;
    *data = zoomStep;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when flag
// 0x80 is set); the sprite's scale drops by a step that is damped to 15/16 each frame, so it eases to a stop.
// State in obj->data: scale, step, then the piece's x, y, z.
void obj_point1_zoom_step15_fab4(struct PointModel *obj)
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

/*
 * Draws 8 sprites that spread out, spin and shrink. obj->data holds a scale, its growth per frame,
 * a turn angle (256 to a turn) and the sprites' size, then 8 x/y/z points. Each point is scaled by
 * scale/256, turned about the vertical axis, tipped a quarter turn about the x axis, mirrored when
 * the object is flipped, offset by the object's position and placed on screen through the camera.
 * Each frame the scale grows by its growth, which slows to 6/7, the angle turns back by 4 and the
 * size (rec->unk4/unk6, the sprite's scale) drops by 6.
 */
void obj_zoom_model8_turn_rem6_fbd4(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleStep;
    s32 angle;
    s32 size;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    angle = *data++;
    size = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleStep;
    scaleStep = (scaleStep * 6) / 7;
    angle -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = angle;
    *data = size;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 2/3 each
   frame), turned by angle 0 around the vertical axis and tipped over a quarter turn (64/256)
   around the x axis so they lie flat; state is 2 words in obj->data (scale, scale speed),
   followed by each piece's offset (x, y, z). */
void obj_zoom_model8_flat_fe28(struct PointModel *obj)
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
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, 0);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 2) / 3;
    data = obj->data;
    *data++ = scale;
    *data = scaleSpeed;
}

/*
 * Effect update (same as obj_point1_zoom_step31_f994): draws one sprite at its
 * 8.8 fixed-point offset from the object and shrinks its scale by a step that
 * slows to 31/32 each frame. State in obj->data: scale, scale step, then the
 * sprite's offset (x, y, z).
 */
void obj_point1_zoom_step31_005c(struct PointModel *obj)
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
    zoom -= zoomStep;
    zoomStep = (zoomStep * 31) / 32;
    sprite->scaleX = zoom;
    sprite->scaleY = zoom;
    data = obj->data;
    *data++ = zoom;
    *data = zoomStep;
}

/*
 * Same as obj_zoom_model8_turn_rem6_fbd4 with 2 sprites: obj->data holds a scale, its growth, a
 * turn angle and the sprites' size, then 2 x/y/z points, each scaled, turned about the vertical
 * axis, tipped a quarter turn, mirrored when flipped, offset by the object's position and placed
 * through the camera. Each frame the growth slows to 6/7, the angle turns back by 4 and the size
 * (rec->unk4/unk6, the sprite's scale) drops by 6.
 */
void obj_zoom_model2_turn_rem6_017c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleStep;
    s32 angle;
    s32 size;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    angle = *data++;
    size = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleStep;
    scaleStep = (scaleStep * 6) / 7;
    angle -= 4;
    size -= 6;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = angle;
    *data = size;
}

/* Effect update: draws 2 pieces that spread out (scale grows by a speed that slows to 6/7 each frame),
   spin around the vertical axis (backwards, 4/256 a frame) and are tipped over a quarter turn
   (64/256) around the x axis, while each sprite shrinks by 6/256 a frame; state is 4 words in
   obj->data (scale, scale speed, spin, sprite scale). */
void obj_zoom_model2_turn_rem6_03d0(struct PointModel *obj)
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
    for (i = 0; i < 2; i++)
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
 * Effect update: two sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a decaying velocity (2/3 per frame), rotated by yaw
 * angle 0 and pitch angle 64, then drawn around the object (mirrored in X
 * when flag 0x80 is set).
 */
void obj_zoom_model2_flat_0624(struct PointModel *obj)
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

/* Effect update: draws 3 pieces that spread out (scale grows by a speed that slows to 6/7 each frame),
   spin around the vertical axis (backwards, 4/256 a frame) and are tipped over a quarter turn
   (64/256) around the x axis, while each sprite shrinks by 6/256 a frame; state is 4 words in
   obj->data (scale, scale speed, spin, sprite scale). */
void obj_zoom_model3_turn_rem6_0858(struct PointModel *obj)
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
    for (i = 0; i < 3; i++)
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

/* Effect update: draws 3 pieces that spread out (scale grows by a speed that slows to 6/7 each frame),
   spin around the vertical axis (backwards, 4/256 a frame) and are tipped over a quarter turn
   (64/256) around the x axis, while each sprite's scale drops by 6/256 a frame; state is 4 words in
   obj->data (scale, scale speed, spin, sprite scale). */
void obj_zoom_model3_turn_rem6_0aac(struct PointModel *obj)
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
    for (i = 0; i < 3; i++)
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

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 2/3 each frame),
   turned an eighth turn (32/256) around the vertical axis and tipped over a quarter turn (64/256)
   around the x axis; state is 2 words in obj->data (scale, scale speed). */
void obj_zoom_model4_turn45_0d00(struct PointModel *obj)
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
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 2) / 3;
    data = obj->data;
    *data++ = scale;
    *data = scaleSpeed;
}
