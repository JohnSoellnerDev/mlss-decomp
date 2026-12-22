/* Points that change height, fall or drift, and turning zoom bursts. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/point1_obj.h"
#include "struct/model_point.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "point1_obj.h"
#include "effect/point_model.h"
#include "effect/point_model_height_turn.h"
#include "globals.h"

// Single point drawn with a pulsing zoom (the sprite's width and height scale): obj->data holds the
// zoom and its step, then 1 x/y/z point. Each frame the zoom moves by the step; above 384 the step
// shrinks by 1, and once the step is negative the zoom never drops below 256.
void obj_pulse_zoom_point(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *words;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    s32 zoom;
    s32 zoomStep;

    words = obj->data;
    zoom = *words++;
    zoomStep = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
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
    rec->unk4 = zoom;
    rec->unk6 = zoom;
    words = obj->data;
    *words++ = zoom;
    *words = zoomStep;
}

// Single point drawn with a growing zoom (the sprite's width and height scale): obj->data holds the
// zoom, then 1 x/y/z point (8.8 fixed, x mirrored when flags bit 7 is set). Each frame the zoom
// grows by 0x40.
void obj_grow_zoom_point(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *words;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    s32 zoom;

    words = obj->data;
    zoom = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += 0x40;
    rec->unk4 = zoom;
    rec->unk6 = zoom;
    words = obj->data;
    *words = zoom;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 7/8 each
   frame), tipped over a quarter turn (64/256) around the x axis and then turned an eighth of a turn
   (32/256) around the z axis; state is 2 words in obj->data (scale, scale speed). */
void obj_turn_zoom4_5830(struct Point1Obj *obj)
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
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, 32);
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

// Single point whose height (8.8 fixed, negative is up) changes by a constant speed each frame,
// drawn at a fixed scale of 0x60 x 0xC0.
void obj_drift_y_60c0(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *words;
    s32 height;
    s32 speed;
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
    rec->unk4 = 96;
    rec->unk6 = 192;
    words = obj->data;
    *words++ = height;
    *words = speed;
}

/*
 * Effect update: draws 1 piece at its offset from obj->data, raised by a height that grows by a
 * constant velocity every frame (mirrored in x if obj->flags bit 7 is set), at scale 0x30 x 0x60.
 * obj->data: height, velocity, then the piece's x, y, z (8.8). Like obj_drift_y_60c0.
 */
void obj_drift_y_3060(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *state;
    s32 height;
    s32 velocity;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    height = *state++;
    velocity = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    height += velocity;
    rec->unk4 = 48; /* scale x */
    rec->unk6 = 96; /* scale y */
    state = obj->data;
    *state++ = height;
    *state = velocity;
}

// Effect update (same as obj_drift_y_60c0 with the sprite scale 0x18 x 0x30): draws one sprite piece at the
// object's position plus its 8.8 offset (x mirrored when flag 0x80 is set) raised by a drift that grows by a
// constant speed each frame. State in obj->data: the drift, its speed, then the piece's x, y, z.
void obj_drift_y_1830(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *state;
    s32 drift;
    s32 driftSpeed;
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
    rec->unk4 = 24;
    rec->unk6 = 48;
    state = obj->data;
    *state++ = drift;
    *state = driftSpeed;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set), pushed down by a fall distance whose
 * speed grows by a gravity of 0x40 each frame; scaled to 0x60 x 0xC0. State in
 * obj->data: fall distance, fall speed, then the sprite's offset (x, y, z).
 */
void obj_fall_y_60c0(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *state;
    s32 fall;
    s32 fallSpeed;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    fall = *state++;
    fallSpeed = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        y += fall;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    fall += fallSpeed;
    fallSpeed += 0x40;
    rec->unk4 = 96;
    rec->unk6 = 192;
    state = obj->data;
    *state++ = fall;
    *state = fallSpeed;
}

/*
 * Effect update, as obj_fall_y_60c0 but scaled to 0x30 x 0x60: draws one sprite at its 8.8
 * fixed-point offset from the object (mirrored in X when flag 0x80 is set), pushed down by a fall
 * distance whose speed grows by a gravity of 0x40 each frame. State in obj->data: fall distance,
 * fall speed, then the sprite's offset (x, y, z).
 */
void obj_fall_y_3060(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *state;
    s32 fall;
    s32 fallSpeed;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    fall = *state++;
    fallSpeed = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        y += fall;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    fall += fallSpeed;
    fallSpeed += 0x40;
    rec->unk4 = 48;
    rec->unk6 = 96;
    state = obj->data;
    *state++ = fall;
    *state = fallSpeed;
}

/*
 * Effect update (same as obj_fall_y_60c0, scaled to 0x18 x 0x30): draws one
 * sprite at its 8.8 fixed-point offset from the object, pushed down by a fall
 * distance whose speed grows by a gravity of 0x40 each frame. State in
 * obj->data: fall distance, fall speed, then the sprite's offset (x, y, z).
 */
void obj_fall_y_1830(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *state;
    s32 fall;
    s32 fallSpeed;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    fall = *state++;
    fallSpeed = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        y += fall;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    fall += fallSpeed;
    fallSpeed += 0x40;
    rec->unk4 = 24;
    rec->unk6 = 48;
    state = obj->data;
    *state++ = fall;
    *state = fallSpeed;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis, with the sprites drawn at double size; state
   is 2 words in obj->data (scale, scale speed), followed by each piece's offset (x, y, z). */
void obj_tilt_zoom8_6128(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 *state;
    struct PartObj *rec;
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
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 8 - scaleSpeed) / 8;
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis and then turned an eighth (32/256) in the
   screen plane, with the sprites drawn at double size; state is 2 words in obj->data (scale, scale
   speed), followed by each piece's offset (x, y, z). */
void obj_turn_zoom4_6310(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    u32 *state;
    struct PartObj *rec;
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
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, 32);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis, with the sprites drawn at double size; state
   is 2 words in obj->data (scale, scale speed), followed by each piece's offset (x, y, z). */
void obj_tilt_zoom8_6560(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 *state;
    struct PartObj *rec;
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
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped a quarter turn (64/256) around the x axis and then an eighth turn (32/256) around the
   z axis, with sprites at double size; state is 2 words in obj->data (scale, scale speed). */
void obj_turn_zoom4_6748(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    u32 *state;
    struct PartObj *rec;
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
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, 32);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}
