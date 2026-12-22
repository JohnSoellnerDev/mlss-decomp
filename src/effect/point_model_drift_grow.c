/* Drifting and growing points, and zoom bursts that spin. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/point1_obj.h"
#include "struct/model_point.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "effect/point_model.h"
#include "effect/point_model_drift_grow.h"
#include "system/ram_routines.h"
#include "struct/point_obj.h"
#include "globals.h"

/* PointObj.flags: the object faces left, so x offsets and angles are mirrored. */
#define POINT_OBJ_MIRRORED 0x80

// One point that drifts with a constant speed while its sprite shrinks: its x/y offset (8.8) grows
// by its speed every frame and the record's width and height lose 0x10 per frame. State in
// obj->data: offX, velX, offY, velY, size, then the point's x, y, z.
void obj_drift_shrink_9050(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 velX;
    u32 velY;
    u32 oamTaken;
    s32 i;
    u32 offX;
    u32 offY;
    u32 size;
    u32 *state;
    struct PartObj *rec;
    u32 rowCount;

    state = obj->data;
    offX = *state++;
    velX = *state++;
    offY = *state++;
    velY = *state++;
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
    size += -0x10;
    rec->unk4 = size;
    rec->unk6 = size;
    state = obj->data;
    *state++ = offX;
    *state++ = velX;
    *state++ = offY;
    *state++ = velY;
    *state = size;
}

/*
 * Effect update: draws 1 piece that drifts at a constant speed. Its x and y offsets grow by their
 * speeds every frame; flags bit 7 mirrors it in x. The record is left unchanged. State is 4 words
 * in obj->data (x offset, x speed, y offset, y speed), then 3 words (x, y, z) for the piece.
 */
void obj_drift_point_9190(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    s32 velX;
    s32 velY;
    s32 offX;
    s32 offY;

    state = obj->data;
    offX = *state++;
    velX = *state++;
    offY = *state++;
    velY = *state++;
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
    state = obj->data;
    *state++ = offX;
    *state++ = velX;
    *state++ = offY;
    *state = velY;
}

/*
 * Effect update: draws 2 pieces whose offsets are scaled by the zoom (8.8) and tilted by a fixed
 * 12/256 turn around the x axis (y/z plane). The zoom grows by its speed every frame and the speed
 * drops to 7/8; state is 2 words in obj->data (zoom, zoom speed), then 3 words per piece.
 */
void obj_zoom_tilt_model2_92b4(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 zoom;
    s32 zoomVel;
    u32 *state;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    zoom = *state++;
    zoomVel = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 7) / 8;
    state = obj->data;
    *state++ = zoom;
    *state = zoomVel;
}

/* Effect update: draws 2 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tilted by the fixed angle 12/256 around the x axis; state is 2 words in obj->data (scale, scale speed). */
void obj_zoom_tilt_model2_948c(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 scale;
    s32 scaleSpeed;
    u32 *state;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    /* each i: its offset (x, y, z) follows the state words */
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 12);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

// Effect update for one point that drifts and grows. Each frame its x/y offset (8.8) moves by its
// speed, and the sprite's x and y scale grow by 0x10 (1/16). State in obj->data: offset x, speed x,
// offset y, speed y, scale, then the point's base offset (x, y, z).
void obj_drift_grow_9664(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    s32 offX;
    s32 offY;
    s32 scale;
    struct PartObj *rec;
    s32 speedX;
    s32 speedY;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    offX = *state++;
    speedX = *state++;
    offY = *state++;
    speedY = *state++;
    scale = *state++;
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
    offX += speedX;
    offY += speedY;
    scale += 0x10;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state++ = offX;
    *state++ = speedX;
    *state++ = offY;
    *state++ = speedY;
    *state = scale;
}

// One point that drifts and spins: its x/y offset grows by its speed every frame and the sprite
// turns 4/256 of a turn per frame (the other way when mirrored by flags bit 7). After 10 frames the
// sprite's scale shrinks by 0x10 per frame. State in obj->data: offX, velX, offY, velY, angle,
// scale, frames, then the point's x, y, z.
void obj_drift_spin_late_shrink_97a4(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    s32 offX;
    s32 velX;
    s32 offY;
    s32 velY;
    s32 angle;
    s32 scale;
    s32 frames;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    offX = *state++;
    velX = *state++;
    offY = *state++;
    velY = *state++;
    angle = *state++;
    scale = *state++;
    frames = *state++;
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
    if (obj->flags & 0x80)
    {
        rec->unkC = (-angle) << 8;
    }
    else
    {
        rec->unkC = angle << 8;
    }
    frames++;
    if (frames > 10)
    {
        scale -= 0x10;
    }
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state++ = offX;
    *state++ = velX;
    *state++ = offY;
    *state++ = velY;
    *state++ = angle;
    *state++ = scale;
    *state = frames;
}

// One point whose sprite grows and spins: the scale (8.8) grows by its step every frame up to 0x100
// (1:1) and the sprite turns 3/256 of a turn per frame (the other way when mirrored by flags bit 7).
// After 52 frames the step becomes -0x10 and the sprite shrinks. State in obj->data: scale,
// scaleStep, frames, angle, then the point's x, y, z.
void obj_grow_spin_shrink_9924(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    s32 scale;
    s32 scaleStep;
    s32 frames;
    struct PartObj *rec;
    u32 rowCount;
    s32 angle;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    scale = *state++;
    scaleStep = *state++;
    frames = *state++;
    angle = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleStep;
    if (scale > 0x100)
    {
        scale = 0x100;
    }
    angle += 3;
    rec->unk4 = scale;
    rec->unk6 = scale;
    if (obj->flags & 0x80)
    {
        rec->unkC = (-angle) << 8;
    }
    else
    {
        rec->unkC = angle << 8;
    }
    frames++;
    if (frames > 0x34)
    {
        scaleStep = -0x10;
    }
    state = obj->data;
    *state++ = scale;
    *state++ = scaleStep;
    *state++ = frames;
    *state = angle;
}

/*
 * Effect update: six sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a fixed velocity, rotated by a yaw that turns 5 steps per
 * frame and a fixed pitch (angle 64), then drawn around the object (mirrored
 * in X when flag 0x80 is set). The record's size fields (unk4/unk6) grow by
 * 10 every frame.
 */
void obj_zoom_spin6_9a84(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 zoom;
    s32 zoomVel;
    s32 yaw;
    s32 size;
    struct PartObj *rec;
    u32 *state;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    zoom = *state++;
    zoomVel = *state++;
    yaw = *state++;
    size = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 6; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    yaw -= 5;
    size += 10;
    rec->unk4 = size;
    rec->unk6 = size;
    state = obj->data;
    *state++ = zoom;
    *state++ = zoomVel;
    *state++ = yaw;
    *state = size;
}

/* Effect update: draws 6 pieces that spread out at a steady speed, spin around the vertical axis
   (backwards, 3/256 a frame) and are tipped over a quarter turn (64/256) around the x axis, while
   each sprite grows by 8/256 a frame up to double size; state is 4 words in obj->data
   (scale, scale speed, spin, sprite scale). */
void obj_zoom_spin6_9cc8(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    s32 spriteScale;
    struct PartObj *rec;
    u32 *state;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    spin = *state++;
    spriteScale = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    /* each i: its offset (x, y, z) follows the state words */
    for (i = 0; i < 6; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    spin -= 3;
    spriteScale += 8;
    if (spriteScale > 0x200)
    {
        spriteScale = 0x200;
    }
    rec->unk4 = spriteScale;
    rec->unk6 = spriteScale;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state++ = spin;
    *state = spriteScale;
}

void obj_spin_zoom5_9f20(struct Point1Obj *obj)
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

/* One point that grows and spins: the record's x/y scale (8.8) grows by 0x10 per frame up to
 * 0x100, and its rotation grows by 0x10 per frame (the other way round when mirrored, flags bit 7).
 * State is 2 words in obj->data (scale, angle), then the point's 3 offset words. */
void obj_grow_spin_point_a1d4(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    s32 scale;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    s32 angle;

    state = obj->data;
    scale = *state++;
    angle = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += 0x10;
    if (scale > 0x100)
    {
        scale = 0x100;
    }
    angle += 0x10;
    rec->unk4 = scale;
    rec->unk6 = scale;
    if (obj->flags & 0x80)
    {
        rec->unkC = (-angle) << 8;
    }
    else
    {
        rec->unkC = angle << 8;
    }
    state = obj->data;
    *state++ = scale;
    *state = angle;
}
