/* Hopping and swinging points, and spinning five-piece models that fall. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/model_point.h"
#include "struct/point1_obj.h"
#include "point1_obj.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "effect/point_model.h"
#include "effect/point_model_swing_spin.h"
#include "struct/point_obj.h"
#include "globals.h"

/* Effect update: draws one piece at its offset (x, y, z) plus a hop offset (x mirrored when flags
   bit 7 is set), then moves the hop: x by its speed, y by a speed that drops by 0x18 a frame and,
   once below -0x100, starts again at 0x100 with the x speed turned round, so the piece hops to and
   fro; y also drifts by 0x80 a frame. State is 4 words in obj->data (x offset, x speed, y offset,
   y speed; 1/256 px), followed by the piece's offset. */
void obj_bounce_reverse_point(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *state;
    s32 hopX;
    s32 speedX;
    s32 hopY;
    s32 speedY;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    hopX = *state++;
    speedX = *state++;
    hopY = *state++;
    speedY = *state++;
    oam = obj->rec->model;
    rowCount = block_flag_byte(obj->rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        x += hopX;
        y += hopY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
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
    state = obj->data;
    *state++ = hopX;
    *state++ = speedX;
    *state++ = hopY;
    *state = speedY;
}

/* Effect update: draws one piece at its offset (x, y, z) plus a swing offset (x mirrored when flags
   bit 7 is set), then moves the swing: its x speed is pulled back by a 64th of the x offset each
   frame, like a spring, and its y speed by a 256th of the x offset, so the piece sways to and fro.
   State is 4 words in obj->data (x offset, y offset, x speed, y speed; 1/256 px), followed by the
   piece's offset. */
void obj_swing_point(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *state;
    s32 swingX;
    s32 swingY;
    s32 speedX;
    s32 speedY;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    s32 t;

    state = obj->data;
    swingX = *state++;
    swingY = *state++;
    speedX = *state++;
    speedY = *state++;
    oam = obj->rec->model;
    rowCount = block_flag_byte(obj->rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        x += swingX;
        y += swingY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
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
    state = obj->data;
    *state++ = swingX;
    *state++ = swingY;
    *state++ = speedX;
    *state = speedY;
}

/*
 * One frame of an object made of five pieces that grows (scale), spins about the vertical axis
 * (angle, +6 per frame), tilts around x and turns a quarter turn around z. Each piece's point is
 * scaled, rotated with the sine/cosine tables (256 steps a turn), placed at the object's position
 * and written as an OAM point. The object's data holds the state: scale, scaleSpeed, sizeAcc,
 * frame, angle. The sprite's scale follows sizeAcc (ending at 0x200); the object faces left when
 * flags bit 7 is set.
 */
void obj_spin_hop_rot90_model5(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 sizeAcc;
    s32 frame;
    s32 angle;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sizeAcc = *data++;
    frame = *data++;
    angle = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    sizeAcc += frame;
    frame++;
    angle += 6;
    rec->unkC = ((obj->flags & 0x80) ? -sizeAcc : sizeAcc) / 8 << 8;
    rec->unk4 = 0x200 - sizeAcc;
    rec->unk6 = 0x200 - sizeAcc;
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
void obj_spin_hop_rot45_model5(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 sizeAcc;
    s32 frame;
    s32 angle;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sizeAcc = *data++;
    frame = *data++;
    angle = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 16);
        MODEL_ROTATE(x, y, 32);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    sizeAcc += frame;
    frame++;
    angle += 6;
    rec->unkC = ((obj->flags & 0x80) ? -sizeAcc : sizeAcc) / 8 << 8;
    rec->unk4 = 0x200 - sizeAcc;
    rec->unk6 = 0x200 - sizeAcc;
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
void obj_spin_swap_model5(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 shrink;
    s32 shrinkSpeed;
    s32 spin;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    spin = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(x, y, 82);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    rec->unkC = ((obj->flags & 0x80) ? -shrink : shrink) / 8 << 8;
    rec->unk4 = 0x200 - shrink;
    rec->unk6 = 0x200 - shrink;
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
void obj_spin_tilt67_model5(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 progress;
    s32 progressStep;
    s32 spin;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    u32 *state;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    progress = *state++;
    progressStep = *state++;
    spin = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 48);
        MODEL_ROTATE(z, x, 82);
        MODEL_ROTATE(x, y, spin);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    progress += progressStep;
    progressStep++;
    spin += 6;
    rec->unkC = ((obj->flags & 0x80) ? -progress : progress) / 8 << 8;
    rec->unk4 = 0x200 - progress;
    rec->unk6 = 0x200 - progress;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state++ = progress;
    *state++ = progressStep;
    *state = spin;
}

/* Effect update: one piece that flies off, falls (gravity 0x40 per frame) and bounces while it spins
   16/256 of a turn per frame (the other way when mirrored by flags bit 7). On each landing its x speed
   halves and it bounces back up at bounceSpeed pixels per frame, which loses 1 per bounce until 0.
   State in obj->data: xOff, xVel, yOff, yVel, bounceSpeed (negative = up), angle, then the offset (x, y, z). */
void obj_bounce_turn_point(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *state;
    s32 xOff;
    s32 xVel;
    s32 angle;
    struct PartObj *rec;
    u32 oamTaken;
    s32 yOff;
    s32 yVel;
    s32 bounceSpeed;
    u32 rowCount;
    s32 i;

    state = obj->data;
    xOff = *state++;
    xVel = *state++;
    yOff = *state++;
    yVel = *state++;
    bounceSpeed = *state++;
    angle = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        x += xOff;
        y += yOff;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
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
    if (obj->flags & 0x80)
    {
        rec->unkC = -angle << 8;
    }
    else
    {
        rec->unkC = angle << 8;
    }
    state = obj->data;
    *state++ = xOff;
    *state++ = xVel;
    *state++ = yOff;
    *state++ = yVel;
    *state++ = bounceSpeed;
    *state = angle;
}

/* PointObj.flags: the object faces left, so x offsets and angles are mirrored. */
#define POINT_OBJ_MIRRORED 0x80

// One point that falls and spins backwards: its x/y offset (8.8) grows by its speed every frame,
// gravity adds 0x20 to the y speed, and the sprite turns -6/256 of a turn per frame (the other way
// when mirrored by flags bit 7). State in obj->data: offX, velX, offY, velY, angle, then the
// point's x, y, z.
void obj_fall_spin_point_a(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 velX;
    s32 velY;
    struct PartObj *rec;
    u32 oamTaken;
    s32 i;
    s32 offX;
    s32 offY;
    s32 angle;
    u32 rowCount;
    u32 *state;

    state = obj->data;
    offX = *state++;
    velX = *state++;
    offY = *state++;
    velY = *state++;
    angle = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        x += offX;
        y += offY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    offX += velX;
    offY += velY;
    velY += 0x20;
    angle += -6;
    rec->unkC = ((obj->flags & 0x80) ? -angle : angle) << 8;
    state = obj->data;
    *state++ = offX;
    *state++ = velX;
    *state++ = offY;
    *state++ = velY;
    *state = angle;
}

// One point that falls and spins forwards: like obj_fall_spin_point_a, its x/y offset (8.8) grows
// by its speed every frame and gravity adds 0x20 to the y speed, but the sprite turns +6/256 of a
// turn per frame (the other way when mirrored). State in obj->data: offX, velX, offY, velY, angle,
// then the point's x, y, z.
void obj_fall_spin_point_b(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 velX;
    s32 velY;
    struct PartObj *rec;
    u32 oamTaken;
    s32 i;
    s32 offX;
    s32 offY;
    s32 angle;
    u32 rowCount;
    u32 *state;

    state = obj->data;
    offX = *state++;
    velX = *state++;
    offY = *state++;
    velY = *state++;
    angle = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        x += offX;
        y += offY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    offX += velX;
    offY += velY;
    velY += 0x20;
    angle += 6;
    rec->unkC = ((obj->flags & POINT_OBJ_MIRRORED) ? -angle : angle) << 8;
    state = obj->data;
    *state++ = offX;
    *state++ = velX;
    *state++ = offY;
    *state++ = velY;
    *state = angle;
}

// One point that slides along y at a constant speed: its y offset (8.8) grows by the speed every frame,
// the x offset is mirrored when the object faces left, and the sprite is sized 0.75 x 1.5 (0xC0 x 0x180).
// State in obj->data: offY, speedY, then the point's x, y, z.
void obj_slide_speed_point(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 speedY;
    u32 offY;
    u32 *state;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    offY = *state++;
    speedY = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        y += offY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    offY += speedY;
    rec->unk4 = 0xC0;
    rec->unk6 = 0x180;
    state = obj->data;
    *state++ = offY;
    *state = speedY;
}
