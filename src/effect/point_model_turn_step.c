/* Spinning four-piece models and stepped-zoom single points. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_turn_step.h"
#include "globals.h"

/*
 * Effect update: four sprites whose offsets (8.8 fixed point) are scaled by a
 * fixed zoom, rotated by a yaw that turns 3 steps per frame and a fixed pitch
 * (angle 64), then drawn around the object (mirrored in X when flag 0x80 is
 * set). The stored zoom velocity is kept but not applied.
 */
void obj_spin_model4_minus3(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 zoom;
    s32 zoomVel;
    s32 yaw;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;
    struct Sprite *sprite;

    data = obj->data;
    zoom = *data++;
    zoomVel = *data++;
    yaw = *data++;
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
    yaw -= 3;
    data = obj->data;
    *data++ = zoom;
    *data++ = zoomVel;
    *data = yaw;
}

/* Effect update: draws 4 pieces at a fixed scale that spin around the vertical axis (3/256 a frame)
   and are tipped over a quarter turn (64/256) around the x axis; state is 3 words in obj->data
   (scale, scale speed (kept, unused here), spin). */
void obj_spin_model4_plus3(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;
    struct Sprite *sprite;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    spin = *data++;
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
    spin += 3;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data = spin;
}

/* Effect update (same as obj_point1_rem_step31_1618): draws one sprite at its offset (8.8
   fixed point) from the object (mirrored in X when flag 0x80 is set) while it shrinks: the
   sprite scale drops by a speed that slows to 31/32 each frame; state is 2 words in obj->data
   (sprite scale, shrink speed) followed by the sprite's offset (x, y, z). */
void obj_point1_zoom_step31(struct PointModel *obj)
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

/* Effect update (like obj_point1_zoom_step31, but slowing to 15/16): draws one sprite at its
   offset (8.8 fixed point) from the object (mirrored in X when flag 0x80 is set) while it
   shrinks: the sprite scale drops by a speed that slows to 15/16 each frame; state is 2 words
   in obj->data (sprite scale, shrink speed) followed by the sprite's offset (x, y, z). */
void obj_point1_zoom_step15(struct PointModel *obj)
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
    shrinkSpeed = (shrinkSpeed * 15) / 16;
    sprite->scaleX = spriteScale;
    sprite->scaleY = spriteScale;
    data = obj->data;
    *data++ = spriteScale;
    *data = shrinkSpeed;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 6/7 each frame),
   spin around the vertical axis (backwards, 4/256 a frame) and are tipped over a quarter turn
   (64/256) around the x axis, while each sprite shrinks by 6/256 a frame; state is 4 words in
   obj->data (scale, scale speed, spin, sprite scale). */
void obj_zoom_model8_turn_rem6(struct PointModel *obj)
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

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 2/3 each
   frame), turned by angle 0 around the vertical axis and tipped over a quarter turn (64/256)
   around the x axis so they lie flat; state is 2 words in obj->data (scale, scale speed),
   followed by each piece's offset (x, y, z). */
void obj_zoom_model8_2aa8(struct PointModel *obj)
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

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   turned by a fixed yaw, tilted by a fixed angle (12/256) and drawn 8 px higher; the record's size
   is set to 0x118. State is 3 words in obj->data (scale, scale speed, yaw). */
void obj_pulse_tilt_turn4(struct PointModel *obj)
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
    for (i = 0; i < 4; i++)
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
    sprite->scaleX = 0x118;
    sprite->scaleY = 0x118;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data = yaw;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// POINT1_OBJ_MIRRORED is set), then damps the zoom kept in the state to 31/32 of its value.
// State in obj->data: the zoom, then the piece's x, y, z.
void obj_point1_decay31_2f58(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    s32 zoom;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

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
    zoom = zoom * 31 / 32;
    data = obj->data;
    *data = zoom;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored
// when the object faces left), then damps the value kept in obj->data[0] to 31/32 of itself.
// State in obj->data: that value, then the piece's x, y, z.
void obj_point1_decay31_3064(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    s32 decay;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 offset;

    data = obj->data;
    decay = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    /* decay * 31 / 32, rounded toward zero */
    offset = (decay << 5) - decay;
    if (offset < 0)
    {
        offset += 0x1F;
    }
    decay = offset >> 5;
    data = obj->data;
    *data = decay;
}

/* Effect update: draws one sprite at the object plus its offset (8.8 fixed point, mirrored in X
   when flag 0x80 is set) and makes it shrink and spin: each frame the sprite scale drops by the
   shrink step plus 6, the step halves and the angle goes back 6/256 of a turn. State is 3 words
   in obj->data (scale, shrink step, angle), followed by the offset (x, y, z). */
void obj_point1_zoom_step_half_3170(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    s32 scale;
    s32 shrink;
    s32 angle;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    shrink = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale = scale - shrink - 6;
    shrink = ((s32)((u32)shrink >> 31) + shrink) >> 1; /* shrink / 2 */
    angle -= 6;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    data = obj->data;
    *data++ = scale;
    *data++ = shrink;
    *data = angle;
}

void obj_point1_zoom_step35_32b8(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 zoom;
    u32 *data;
    s32 step;
    s32 phase;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    step = *data++;
    phase = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom = zoom - step + 6;
    step = (step * 3) / 5;
    phase += 6;
    sprite->scaleX = zoom;
    sprite->scaleY = zoom;
    sprite->rotation = (obj->mirrored ? -phase : phase) << 8;
    data = obj->data;
    *data++ = zoom;
    *data++ = step;
    *data = phase;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when flag
// 0x80 is set) and shrinks the sprite from 1.25x (0x140) by 1/256 per frame. State in obj->data: a word that
// is kept as it is, the age, then the piece's x, y, z.
void obj_point1_rem140_3404(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 *data;
    u32 keptWord;
    u32 age;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    keptWord = *data++;
    age = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    age += 1;
    sprite->scaleX = 0x140 - age;
    sprite->scaleY = 0x140 - age;
    data = obj->data;
    *data++ = keptWord;
    *data = age;
}
