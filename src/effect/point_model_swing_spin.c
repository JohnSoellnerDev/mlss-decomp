/* Hopping and swinging points, and spinning five-piece models that fall. */

#include "global.h"
#include "effect/point_model.h"
#include "effect/point_model_swing_spin.h"
#include "globals.h"

/* Effect update: draws one piece at its offset (x, y, z) plus a hop offset (x mirrored when flags
   bit 7 is set), then moves the hop: x by its speed, y by a speed that drops by 0x18 a frame and,
   once below -0x100, starts again at 0x100 with the x speed turned round, so the piece hops to and
   fro; y also drifts by 0x80 a frame. State is 4 words in obj->data (x offset, x speed, y offset,
   y speed; 1/256 px), followed by the piece's offset. */
void obj_bounce_reverse_point(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 hopX;
    s32 speedX;
    s32 hopY;
    s32 speedY;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    hopX = *data++;
    speedX = *data++;
    hopY = *data++;
    speedY = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += hopX;
        y += hopY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    hopX += speedX;
    speedY -= 0x18;
    if (speedY < -0x100)
    {
        speedY = 0x100;
        speedX = -speedX;
    }
    hopY += speedY;
    hopY += 0x80;
    data = obj->data;
    *data++ = hopX;
    *data++ = speedX;
    *data++ = hopY;
    *data = speedY;
}

/* Effect update: draws one piece at its offset (x, y, z) plus a swing offset (x mirrored when flags
   bit 7 is set), then moves the swing: its x speed is pulled back by a 64th of the x offset each
   frame, like a spring, and its y speed by a 256th of the x offset, so the piece sways to and fro.
   State is 4 words in obj->data (x offset, y offset, x speed, y speed; 1/256 px), followed by the
   piece's offset. */
void obj_swing_point(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 swingX;
    s32 swingY;
    s32 speedX;
    s32 speedY;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    s32 t;

    data = obj->data;
    swingX = *data++;
    swingY = *data++;
    speedX = *data++;
    speedY = *data++;
    MODEL_BEGIN(oam, partCount, oamTaken, obj->sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += swingX;
        y += swingY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    /* speedX -= swingX / 64 */
    t = swingX;
    if (t < 0)
    {
        t += 0x3F;
    }
    t >>= 6;
    speedX -= t;
    swingX += speedX;
    /* speedY -= swingX / 256 */
    t = swingX;
    if (t < 0)
    {
        t += 0xFF;
    }
    t >>= 8;
    speedY -= t;
    swingY += speedY;
    data = obj->data;
    *data++ = swingX;
    *data++ = swingY;
    *data++ = speedX;
    *data = speedY;
}

/*
 * One frame of an object made of five pieces that grows (scale), spins about the vertical axis
 * (angle, +6 per frame), tilts around x and turns a quarter turn around z. Each piece's point is
 * scaled, rotated with the sine/cosine tables (256 steps a turn), placed at the object's position
 * and written as an OAM point. The object's data holds the state: scale, scaleSpeed, sizeAcc,
 * frame, angle. The sprite's scale follows sizeAcc (ending at 0x200); the object faces left when
 * flags bit 7 is set.
 */
void obj_spin_hop_rot90_model5(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 sizeAcc;
    s32 frame;
    s32 angle;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sizeAcc = *data++;
    frame = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    sizeAcc += frame;
    frame++;
    angle += 6;
    sprite->rotation = (obj->mirrored ? -sizeAcc : sizeAcc) / 8 << 8;
    sprite->scaleX = 0x200 - sizeAcc;
    sprite->scaleY = 0x200 - sizeAcc;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = sizeAcc;
    *data++ = frame;
    *data = angle;
}

/*
 * One frame of an object made of five pieces that grows (scale), spins about the vertical axis
 * (angle, +6 per frame), tilts around x and turns 45 degrees around z. Each piece's point is
 * scaled, rotated with the sine/cosine tables (256 steps a turn), placed at the object's position
 * and written as an OAM point. The object's data holds the state: scale, scaleSpeed, sizeAcc,
 * frame, angle. The sprite's scale follows sizeAcc (ending at 0x200); the object faces left when
 * flags bit 7 is set.
 */
void obj_spin_hop_rot45_model5(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 sizeAcc;
    s32 frame;
    s32 angle;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sizeAcc = *data++;
    frame = *data++;
    angle = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 32);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    sizeAcc += frame;
    frame++;
    angle += 6;
    sprite->rotation = (obj->mirrored ? -sizeAcc : sizeAcc) / 8 << 8;
    sprite->scaleX = 0x200 - sizeAcc;
    sprite->scaleY = 0x200 - sizeAcc;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = sizeAcc;
    *data++ = frame;
    *data = angle;
}

// Effect update: five sprite pieces tilt around the x axis, spin about the y axis and turn around the
// z axis, then are drawn around the object's position (mirrored in x when flag 0x80 is set). The
// effect zooms out: its scale and shrink step grow each frame and its angle keeps spinning.
// obj->data holds, in order, scale, scaleSpeed, shrink, shrinkSpeed and spin, then the five pieces'
// offsets (x, y, z).
void obj_spin_swap_model5(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 shrink;
    s32 shrinkSpeed;
    s32 spin;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    spin = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(x, y, 82);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -shrink : shrink) / 8 << 8;
    sprite->scaleX = 0x200 - shrink;
    sprite->scaleY = 0x200 - shrink;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

/* Effect update: draws 5 pieces that spread out (scale grows by scaleSpeed, which slows to 3/4 each
 * frame). Each piece is tipped by 48/256 of a turn around the x axis, turned by 82/256 around the y
 * axis and spun by spin around the z axis, then drawn at the object's position (mirrored when flags
 * bit 7 is set). The record's sprite angle and scale follow progress, which speeds up each frame.
 * State is 5 words in obj->data (scale, scaleSpeed, progress, progressStep, spin), then each piece's
 * offset (x, y, z). */
void obj_spin_tilt67_model5(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 progress;
    s32 progressStep;
    s32 spin;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    progress = *data++;
    progressStep = *data++;
    spin = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 48);
        MODEL_ROTATE(z, x, 82);
        MODEL_ROTATE(x, y, spin);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    progress += progressStep;
    progressStep++;
    spin += 6;
    sprite->rotation = (obj->mirrored ? -progress : progress) / 8 << 8;
    sprite->scaleX = 0x200 - progress;
    sprite->scaleY = 0x200 - progress;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = progress;
    *data++ = progressStep;
    *data = spin;
}

/* Effect update: one piece that flies off, falls (gravity 0x40 per frame) and bounces while it spins
   16/256 of a turn per frame (the other way when mirrored by flags bit 7). On each landing its x speed
   halves and it bounces back up at bounceSpeed pixels per frame, which loses 1 per bounce until 0.
   State in obj->data: xOff, xVel, yOff, yVel, bounceSpeed (negative = up), angle, then the offset (x, y, z). */
void obj_bounce_turn_point(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    s32 *data;
    s32 xOff;
    s32 xVel;
    s32 angle;
    struct Sprite *sprite;
    u32 oamTaken;
    s32 yOff;
    s32 yVel;
    s32 bounceSpeed;
    u32 partCount;
    s32 i;

    data = obj->data;
    xOff = *data++;
    xVel = *data++;
    yOff = *data++;
    yVel = *data++;
    bounceSpeed = *data++;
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
    xOff += xVel;
    yOff += yVel;
    yVel += 0x40;
    if (yOff > 0)
    {
        /* landed: bounce */
        xVel = xVel / 2;
        yOff = 0;
        bounceSpeed++;
        if (bounceSpeed > 0)
        {
            bounceSpeed = 0;
        }
        yVel = bounceSpeed << 8;
    }
    angle += 0x10;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    data = obj->data;
    *data++ = xOff;
    *data++ = xVel;
    *data++ = yOff;
    *data++ = yVel;
    *data++ = bounceSpeed;
    *data = angle;
}

/* PointObj.flags: the object faces left, so x offsets and angles are mirrored. */
// One point that falls and spins backwards: its x/y offset (8.8) grows by its speed every frame,
// gravity adds 0x20 to the y speed, and the sprite turns -6/256 of a turn per frame (the other way
// when mirrored by flags bit 7). State in obj->data: offX, velX, offY, velY, angle, then the
// point's x, y, z.
void obj_fall_spin_point_a(struct PointModel *obj)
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
    velY += 0x20;
    angle += -6;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    data = obj->data;
    *data++ = offX;
    *data++ = velX;
    *data++ = offY;
    *data++ = velY;
    *data = angle;
}

// One point that falls and spins forwards: like obj_fall_spin_point_a, its x/y offset (8.8) grows
// by its speed every frame and gravity adds 0x20 to the y speed, but the sprite turns +6/256 of a
// turn per frame (the other way when mirrored). State in obj->data: offX, velX, offY, velY, angle,
// then the point's x, y, z.
void obj_fall_spin_point_b(struct PointModel *obj)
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
    velY += 0x20;
    angle += 6;
    sprite->rotation = (obj->mirrored ? -angle : angle) << 8;
    data = obj->data;
    *data++ = offX;
    *data++ = velX;
    *data++ = offY;
    *data++ = velY;
    *data = angle;
}

// One point that slides along y at a constant speed: its y offset (8.8) grows by the speed every frame,
// the x offset is mirrored when the object faces left, and the sprite is sized 0.75 x 1.5 (0xC0 x 0x180).
// State in obj->data: offY, speedY, then the point's x, y, z.
void obj_slide_speed_point(struct PointModel *obj)
{
    s32 x, y, z;
    struct OamNode *oam;
    u32 speedY;
    u32 offY;
    u32 *data;
    struct Sprite *sprite;
    u32 partCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    offY = *data++;
    speedY = *data++;
    sprite = obj->sprite;
    MODEL_BEGIN(oam, partCount, oamTaken, sprite);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += offY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, partCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    offY += speedY;
    sprite->scaleX = 0xC0;
    sprite->scaleY = 0x180;
    data = obj->data;
    *data++ = offY;
    *data = speedY;
}
