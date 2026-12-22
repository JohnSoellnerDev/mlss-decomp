/* Drifting and hopping points, shrinking-offset models and spinning bursts. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_drift_hop.h"
#include "globals.h"

/* PointObj.flags: the object faces left, so x offsets and angles are mirrored. */
// Single point whose height (8.8 fixed, negative is up) changes by a constant speed each frame,
// drawn at a fixed size of 0x60 x 0xC0.
void obj_drift_y_60c0_7d08(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 speed;
    u32 height;
    u32 *data;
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
    sprite->scaleX = 0x60;
    sprite->scaleY = 0xC0;
    data = obj->data;
    *data++ = height;
    *data = speed;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when flag
// 0x80 is set) raised by a drift that grows by a constant speed each frame; the sprite is sized 0x30 x 0x60.
// State in obj->data: the drift, its speed, then the piece's x, y, z.
void obj_drift_y_3060_7e24(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 driftSpeed;
    u32 drift;
    u32 *data;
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
    sprite->scaleX = 0x30;
    sprite->scaleY = 0x60;
    data = obj->data;
    *data++ = drift;
    *data = driftSpeed;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set), with y moved by a drift that grows by a constant speed each frame; the sprite's
   scale is left alone. obj->data holds the drift, its speed, then the piece's offset (x, y, z). */
void obj_drift_y_keep_7f40(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 speed;
    u32 drift;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    drift = *data++;
    speed = *data++;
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
    drift += speed;
    data = obj->data;
    *data++ = drift;
    *data = speed;
}

// One point hops and spins: it falls (gravity 0x40), and each time it lands its sideways speed
// halves and it bounces up with the next bounce speed (bounce * 0x100, rising to 0); it turns by 4 per frame.
void obj_bounce_spin_point_8050(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 xOff;
    s32 velX;
    s32 angle;
    struct Sprite *sprite;
    u32 oamTaken;
    s32 i;
    u32 partCount;
    s32 yOff;
    s32 velY;
    s32 bounce;
    u32 *data;

    data = obj->data;
    xOff = *data++;
    velX = *data++;
    yOff = *data++;
    velY = *data++;
    bounce = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += xOff;
        y += yOff;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    xOff += velX;
    yOff += velY;
    velY += 0x40;
    if (yOff > 0)
    {
        /* landed: bounce */
        velX /= 2;
        yOff = 0;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        velY = bounce << 8;
    }
    angle += 4;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    data = obj->data;
    *data++ = xOff;
    *data++ = velX;
    *data++ = yOff;
    *data++ = velY;
    *data++ = bounce;
    *data = angle;
}

// One point hops and spins: it bounces off the floor, drifts sideways and turns by 0x10 per frame.
// obj->data holds the state (x offset, side speed, height, fall speed, bounce, angle), then the point.
// Each bounce halves the side speed and kicks it up by bounce * 0x100; bounce counts up to 0.
void obj_bounce_spin16_point_81d0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 xOff;
    s32 sideVel;
    s32 angle;
    struct Sprite *sprite;
    u32 oamTaken;
    s32 i;
    u32 partCount;
    s32 height;
    s32 fallVel;
    s32 bounce;
    u32 *data;

    data = obj->data;
    xOff = *data++;
    sideVel = *data++;
    height = *data++;
    fallVel = *data++;
    bounce = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += xOff;
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    xOff += sideVel;
    height += fallVel;
    fallVel += 0x40;
    if (height > 0)
    {
        /* hit the floor */
        sideVel /= 2;
        height = 0;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        fallVel = bounce << 8;
    }
    angle += 0x10;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    data = obj->data;
    *data++ = xOff;
    *data++ = sideVel;
    *data++ = height;
    *data++ = fallVel;
    *data++ = bounce;
    *data = angle;
}

/* Effect update: one point hops along the floor. It drifts sideways (mirrored when flags bit 7 is set),
   falls under gravity 0x40, and on landing loses half its sideways speed and bounces up again with
   rebound << 8 (rebound counts up to 0, so each bounce is lower). It spins by 0x10 per frame.
   State is 6 words in obj->data, then the point's x, y, z offset. */
void obj_bounce_spin16_point_8350(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 xOff;
    s32 sideSpeed;
    s32 angle;
    struct Sprite *sprite;
    u32 oamTaken;
    s32 i;
    u32 partCount;
    s32 height;
    s32 fallSpeed;
    s32 rebound;
    u32 *data;

    data = obj->data;
    xOff = *data++;
    sideSpeed = *data++;
    height = *data++;
    fallSpeed = *data++;
    rebound = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += xOff;
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    xOff += sideSpeed;
    height += fallSpeed;
    fallSpeed += 0x40;
    /* landed: lose half the sideways speed and bounce back up, a little weaker each time */
    if (height > 0)
    {
        sideSpeed /= 2;
        height = 0;
        rebound++;
        if (rebound > 0)
        {
            rebound = 0;
        }
        fallSpeed = rebound << 8;
    }
    angle += 0x10;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    data = obj->data;
    *data++ = xOff;
    *data++ = sideSpeed;
    *data++ = height;
    *data++ = fallSpeed;
    *data++ = rebound;
    *data = angle;
}

// One point drifts sideways and up while it spins by 4 per frame and shrinks by 0xC per frame.
// State in obj->data: offX, velX, offY, velY, angle, size, then the point's x, y, z.
void obj_drift_spin_shrink_84d0(struct PointModel *obj)
{
    s32 offX;
    s32 velX;
    s32 offY;
    s32 velY;
    s32 angle;
    u32 size;
    s32 x, y, z;
    struct OamNode *oam;
    u32 oamTaken;
    s32 i;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;

    data = obj->data;
    offX = *data++;
    velX = *data++;
    offY = *data++;
    velY = *data++;
    angle = *data++;
    size = *data++;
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
    angle += 4;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    size -= 0xc;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = offX;
    *data++ = velX;
    *data++ = offY;
    *data++ = velY;
    *data++ = angle;
    *data = size;
}

void obj_spin_zoom5_863c(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleVel;
    s32 angle;
    s32 offX;
    s32 offXVel;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    angle = *data++;
    offX = *data++;
    offXVel = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 64);
        x += offX;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale -= scaleVel;
    angle += 8;
    offX -= offXVel;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data++ = angle;
    *data++ = offX;
    *data = offXVel;
}

// Effect update: draws five sprite pieces at the object's position plus their 8.8 offsets, all lifted by a
// shared y offset that rises 4 pixels (0x400) per frame, while the sprite shrinks by 0x20 per frame.
// State in obj->data: scale, y offset, then each piece's x, y, z.
void obj_shrink_y_offset5_88f0(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 oamTaken;
    u32 scale;
    u32 yOffset;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    s32 i;

    data = obj->data;
    scale = *data++;
    yOffset = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    yOffset += -0x400;
    scale -= 0x20;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scale;
    *data = yOffset;
}

/*
 * Effect update: draws five sprites at their 8.8 fixed-point offsets from the
 * object (mirrored in X when flag 0x80 is set), all lifted by a rise that grows
 * by 0x400 (4 pixels) per frame, while the record's size shrinks by 0x20 per
 * frame. State in obj->data: size, y offset, then each sprite's offset (x, y, z).
 */
void obj_shrink_y_offset5_8a10(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 oamTaken;
    u32 size;
    u32 yOff;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    s32 i;

    data = obj->data;
    size = *data++;
    yOff = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += yOff;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    yOff += -0x400;
    size -= 0x20;
    sprite->scaleX = size;
    sprite->scaleY = size;
    data = obj->data;
    *data++ = size;
    *data = yOff;
}

// Effect update: draws five sprite pieces at the object's position plus their 8.8 offsets, all lifted by a
// shared y offset that rises 4 pixels (0x400) per frame, while the sprite shrinks by 0x20 per frame.
// State in obj->data: scale, y offset, then each piece's x, y, z.
void obj_shrink_y_offset5_8b30(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 oamTaken;
    u32 scale;
    u32 yOffset;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    s32 i;

    data = obj->data;
    scale = *data++;
    yOffset = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    yOffset += -0x400;
    scale -= 0x20;
    sprite->scaleX = scale;
    sprite->scaleY = scale;
    data = obj->data;
    *data++ = scale;
    *data = yOffset;
}

// One point bounces and drifts sideways. State in obj->data: x offset, side speed, height, fall speed,
// bounce,
// one word kept as is, then the point's x, y, z. Gravity adds 0x40 to the fall speed; each landing halves the
// side speed and kicks the point up by bounce * 0x100, bounce counting up to 0.
void obj_bounce_x_point_8c50(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 kept;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 offX;
    s32 sideVel;
    s32 height;
    s32 fallVel;
    s32 bounce;
    u32 *data;
    struct Sprite *sprite;

    data = obj->data;
    offX = *data++;
    sideVel = *data++;
    height = *data++;
    fallVel = *data++;
    bounce = *data++;
    kept = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += offX;
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    offX += sideVel;
    height += fallVel;
    fallVel += 0x40;
    if (height > 0)
    {
        /* landed */
        sideVel /= 2;
        height = 0;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        fallVel = bounce << 8;
    }
    data = obj->data;
    *data++ = offX;
    *data++ = sideVel;
    *data++ = height;
    *data++ = fallVel;
    *data++ = bounce;
    *data = kept;
}

// One point that bounces while drifting sideways: its x/y offsets (8.8) grow by their speeds,
// gravity adds 0x40 to the fall speed, and on each landing (offY > 0) the side speed halves and
// the point rebounds at bounce << 8, bounce rising towards 0 (no more rebounds). State in
// obj->data: offX, velX, offY, velY, bounce, a kept word, then the point's x, y, z.
void obj_bounce_x_point_8da4(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 kept;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 offX;
    s32 velX;
    s32 offY;
    s32 velY;
    s32 bounce;
    u32 *data;
    struct Sprite *sprite;

    data = obj->data;
    offX = *data++;
    velX = *data++;
    offY = *data++;
    velY = *data++;
    bounce = *data++;
    kept = *data++;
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
    velY += 0x40;
    if (offY > 0)
    {
        /* landed: slow down sideways and rebound a little weaker */
        velX /= 2;
        offY = 0;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        velY = bounce << 8;
    }
    data = obj->data;
    *data++ = offX;
    *data++ = velX;
    *data++ = offY;
    *data++ = velY;
    *data++ = bounce;
    *data = kept;
}

// One point that is thrown sideways and falls fast while spinning slowly: its x/y offset (8.8)
// grows by its speed every frame, gravity adds 0x40 to the y speed, and the sprite turns +2/256 of
// a turn per frame (the other way when mirrored). State in obj->data: offX, velX, offY, velY,
// angle, then the point's x, y, z.
void obj_fall_x_spin_point_8ef8(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 velX;
    s32 velY;
    struct Sprite *sprite;
    u32 oamTaken;
    s32 i;
    s32 offX;
    s32 offY;
    s32 angle;
    u32 partCount;
    u32 *data;

    data = obj->data;
    offX = *data++;
    velX = *data++;
    offY = *data++;
    velY = *data++;
    angle = *data++;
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
    velY += 0x40;
    angle += 2;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    data = obj->data;
    *data++ = offX;
    *data++ = velX;
    *data++ = offY;
    *data++ = velY;
    *data = angle;
}
