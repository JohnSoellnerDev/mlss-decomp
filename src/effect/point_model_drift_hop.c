/* Drifting and hopping points, shrinking-offset models and spinning bursts. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "effect/point_model.h"
#include "effect/point_model_drift_hop.h"
#include "struct/point_obj.h"
#include "struct/model_point.h"
#include "globals.h"

/* PointObj.flags: the object faces left, so x offsets and angles are mirrored. */
#define POINT_OBJ_MIRRORED 0x80

// Single point whose height (8.8 fixed, negative is up) changes by a constant speed each frame,
// drawn at a fixed size of 0x60 x 0xC0.
void obj_drift_y_60c0_7d08(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 speed;
    u32 height;
    u32 *words;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    height = *words++;
    speed = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    height += speed;
    rec->unk4 = 0x60;
    rec->unk6 = 0xC0;
    words = obj->data;
    *words++ = height;
    *words = speed;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when flag
// 0x80 is set) raised by a drift that grows by a constant speed each frame; the sprite is sized 0x30 x 0x60.
// State in obj->data: the drift, its speed, then the piece's x, y, z.
void obj_drift_y_3060_7e24(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 driftSpeed;
    u32 drift;
    u32 *state;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    drift = *state++;
    driftSpeed = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        y += drift;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    drift += driftSpeed;
    rec->unk4 = 0x30;
    rec->unk6 = 0x60;
    state = obj->data;
    *state++ = drift;
    *state = driftSpeed;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set), with y moved by a drift that grows by a constant speed each frame; the sprite's
   scale is left alone. obj->data holds the drift, its speed, then the piece's offset (x, y, z). */
void obj_drift_y_keep_7f40(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 speed;
    u32 drift;
    u32 *state;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    drift = *state++;
    speed = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        y += drift;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    drift += speed;
    state = obj->data;
    *state++ = drift;
    *state = speed;
}

// One point hops and spins: it falls (gravity 0x40), and each time it lands its sideways speed
// halves and it bounces up with the next bounce speed (bounce * 0x100, rising to 0); it turns by 4 per frame.
void obj_bounce_spin_point_8050(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 xOff;
    s32 velX;
    s32 angle;
    struct PartObj *rec;
    u32 oamTaken;
    s32 i;
    u32 rowCount;
    s32 yOff;
    s32 velY;
    s32 bounce;
    u32 *words;

    words = obj->data;
    xOff = *words++;
    velX = *words++;
    yOff = *words++;
    velY = *words++;
    bounce = *words++;
    angle = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        x += xOff;
        y += yOff;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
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
    rec->unkC = ((obj->flags & 0x80) ? -angle : angle) << 8;
    words = obj->data;
    *words++ = xOff;
    *words++ = velX;
    *words++ = yOff;
    *words++ = velY;
    *words++ = bounce;
    *words = angle;
}

// One point hops and spins: it bounces off the floor, drifts sideways and turns by 0x10 per frame.
// obj->data holds the state (x offset, side speed, height, fall speed, bounce, angle), then the point.
// Each bounce halves the side speed and kicks it up by bounce * 0x100; bounce counts up to 0.
void obj_bounce_spin16_point_81d0(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 xOff;
    s32 sideVel;
    s32 angle;
    struct PartObj *rec;
    u32 oamTaken;
    s32 i;
    u32 rowCount;
    s32 height;
    s32 fallVel;
    s32 bounce;
    u32 *words;

    words = obj->data;
    xOff = *words++;
    sideVel = *words++;
    height = *words++;
    fallVel = *words++;
    bounce = *words++;
    angle = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        x += xOff;
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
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
    rec->unkC = ((obj->flags & POINT_OBJ_MIRRORED) ? -angle : angle) << 8;
    words = obj->data;
    *words++ = xOff;
    *words++ = sideVel;
    *words++ = height;
    *words++ = fallVel;
    *words++ = bounce;
    *words = angle;
}

/* Effect update: one point hops along the floor. It drifts sideways (mirrored when flags bit 7 is set),
   falls under gravity 0x40, and on landing loses half its sideways speed and bounces up again with
   rebound << 8 (rebound counts up to 0, so each bounce is lower). It spins by 0x10 per frame.
   State is 6 words in obj->data, then the point's x, y, z offset. */
void obj_bounce_spin16_point_8350(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 xOff;
    s32 sideSpeed;
    s32 angle;
    struct PartObj *rec;
    u32 oamTaken;
    s32 i;
    u32 rowCount;
    s32 height;
    s32 fallSpeed;
    s32 rebound;
    u32 *state;

    state = obj->data;
    xOff = *state++;
    sideSpeed = *state++;
    height = *state++;
    fallSpeed = *state++;
    rebound = *state++;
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
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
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
    rec->unkC = ((obj->flags & 0x80) ? -angle : angle) << 8;
    state = obj->data;
    *state++ = xOff;
    *state++ = sideSpeed;
    *state++ = height;
    *state++ = fallSpeed;
    *state++ = rebound;
    *state = angle;
}

// One point drifts sideways and up while it spins by 4 per frame and shrinks by 0xC per frame.
// State in obj->data: offX, velX, offY, velY, angle, size, then the point's x, y, z.
void obj_drift_spin_shrink_84d0(struct PointObj *obj)
{
    s32 offX;
    s32 velX;
    s32 offY;
    s32 velY;
    s32 angle;
    u32 size;
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 oamTaken;
    s32 i;
    u32 *state;
    struct PartObj *rec;
    u32 rowCount;

    state = obj->data;
    offX = *state++;
    velX = *state++;
    offY = *state++;
    velY = *state++;
    angle = *state++;
    size = *state++;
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
    angle += 4;
    rec->unkC = ((obj->flags & POINT_OBJ_MIRRORED) ? -angle : angle) << 8;
    size -= 0xc;
    rec->unk4 = size;
    rec->unk6 = size;
    state = obj->data;
    *state++ = offX;
    *state++ = velX;
    *state++ = offY;
    *state++ = velY;
    *state++ = angle;
    *state = size;
}

void obj_spin_zoom5_863c(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleVel;
    s32 angle;
    s32 offX;
    s32 offXVel;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    angle = *data++;
    offX = *data++;
    offXVel = *data++;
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
        x += offX;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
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
void obj_shrink_y_offset5_88f0(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 oamTaken;
    u32 scale;
    u32 yOffset;
    u32 *state;
    struct PartObj *rec;
    u32 rowCount;
    s32 i;

    state = obj->data;
    scale = *state++;
    yOffset = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    yOffset += -0x400;
    scale -= 0x20;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state++ = scale;
    *state = yOffset;
}

/*
 * Effect update: draws five sprites at their 8.8 fixed-point offsets from the
 * object (mirrored in X when flag 0x80 is set), all lifted by a rise that grows
 * by 0x400 (4 pixels) per frame, while the record's size shrinks by 0x20 per
 * frame. State in obj->data: size, y offset, then each sprite's offset (x, y, z).
 */
void obj_shrink_y_offset5_8a10(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 oamTaken;
    u32 size;
    u32 yOff;
    u32 *state;
    struct PartObj *rec;
    u32 rowCount;
    s32 i;

    state = obj->data;
    size = *state++;
    yOff = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        y += yOff;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    yOff += -0x400;
    size -= 0x20;
    rec->unk4 = size;
    rec->unk6 = size;
    state = obj->data;
    *state++ = size;
    *state = yOff;
}

// Effect update: draws five sprite pieces at the object's position plus their 8.8 offsets, all lifted by a
// shared y offset that rises 4 pixels (0x400) per frame, while the sprite shrinks by 0x20 per frame.
// State in obj->data: scale, y offset, then each piece's x, y, z.
void obj_shrink_y_offset5_8b30(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 oamTaken;
    u32 scale;
    u32 yOffset;
    u32 *state;
    struct PartObj *rec;
    u32 rowCount;
    s32 i;

    state = obj->data;
    scale = *state++;
    yOffset = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    yOffset += -0x400;
    scale -= 0x20;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state++ = scale;
    *state = yOffset;
}

// One point bounces and drifts sideways. State in obj->data: x offset, side speed, height, fall speed,
// bounce,
// one word kept as is, then the point's x, y, z. Gravity adds 0x40 to the fall speed; each landing halves the
// side speed and kicks the point up by bounce * 0x100, bounce counting up to 0.
void obj_bounce_x_point_8c50(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 kept;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    s32 offX;
    s32 sideVel;
    s32 height;
    s32 fallVel;
    s32 bounce;
    u32 *state;
    struct PartObj *rec;

    state = obj->data;
    offX = *state++;
    sideVel = *state++;
    height = *state++;
    fallVel = *state++;
    bounce = *state++;
    kept = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        x += offX;
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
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
    state = obj->data;
    *state++ = offX;
    *state++ = sideVel;
    *state++ = height;
    *state++ = fallVel;
    *state++ = bounce;
    *state = kept;
}

// One point that bounces while drifting sideways: its x/y offsets (8.8) grow by their speeds,
// gravity adds 0x40 to the fall speed, and on each landing (offY > 0) the side speed halves and
// the point rebounds at bounce << 8, bounce rising towards 0 (no more rebounds). State in
// obj->data: offX, velX, offY, velY, bounce, a kept word, then the point's x, y, z.
void obj_bounce_x_point_8da4(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 kept;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    s32 offX;
    s32 velX;
    s32 offY;
    s32 velY;
    s32 bounce;
    u32 *state;
    struct PartObj *rec;

    state = obj->data;
    offX = *state++;
    velX = *state++;
    offY = *state++;
    velY = *state++;
    bounce = *state++;
    kept = *state++;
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
    state = obj->data;
    *state++ = offX;
    *state++ = velX;
    *state++ = offY;
    *state++ = velY;
    *state++ = bounce;
    *state = kept;
}

// One point that is thrown sideways and falls fast while spinning slowly: its x/y offset (8.8)
// grows by its speed every frame, gravity adds 0x40 to the y speed, and the sprite turns +2/256 of
// a turn per frame (the other way when mirrored). State in obj->data: offX, velX, offY, velY,
// angle, then the point's x, y, z.
void obj_fall_x_spin_point_8ef8(struct PointObj *obj)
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
    velY += 0x40;
    angle += 2;
    rec->unkC = ((obj->flags & POINT_OBJ_MIRRORED) ? -angle : angle) << 8;
    state = obj->data;
    *state++ = offX;
    *state++ = velX;
    *state++ = offY;
    *state++ = velY;
    *state = angle;
}
