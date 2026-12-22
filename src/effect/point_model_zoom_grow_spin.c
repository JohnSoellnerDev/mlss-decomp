/* Sprite-list draw and the zoom-grow and zoom-spin point-model updates, with single points and
 * four- to six-piece bursts. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/point1_obj.h"
#include "struct/model_point.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "point1_obj.h"
#include "system/ram_routines.h"
#include "effect/point_model.h"
#include "effect/point_model_zoom_grow_spin.h"
#include "globals.h"

/* Draws a two-point sprite object. data[0] is its scale (8.8 fixed point) and data[1] the scale's
 * velocity. Each point is scaled, rotated with the table entries at index 0, offset by the object's
 * position and placed through the camera. Then the scale grows by its velocity and the velocity
 * decays by a quarter. */
void sprite_list_draw(struct Point1Obj *self)
{
    register struct Point1Obj *obj asm("r6") = self;
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 scale;
    s32 scaleVel;
    u32 *cursor;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    cursor = obj->data;
    scale = *cursor++;
    scaleVel = *cursor++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, cursor);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 0);
        y -= 0x400;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    cursor = obj->data;
    *cursor++ = scale;
    *cursor = scaleVel;
}

/* The copy of sprite_list_draw, spawned by spawn_sprite_list_draw_copy: draws a two-point sprite
 * object. data[0] is its scale (8.8 fixed point) and data[1] the scale's velocity. Each point is
 * scaled, rotated with the table entries at index 0, offset by the object's position and placed
 * through the camera. Then the scale grows by its velocity and the velocity decays by a quarter. */
void sprite_list_draw_copy(struct Point1Obj *self)
{
    register struct Point1Obj *obj asm("r6") = self;
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 scale;
    s32 scaleVel;
    u32 *cursor;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    cursor = obj->data;
    scale = *cursor++;
    scaleVel = *cursor++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, cursor);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 0);
        y -= 0x400;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    cursor = obj->data;
    *cursor++ = scale;
    *cursor = scaleVel;
}

/* Draws a two-point sprite object, the same as sprite_list_draw (this copy is spawned by
 * spawn_sprite_list_draw_copy). data[0] is its scale (8.8 fixed point) and data[1] the scale's
 * velocity. Each point is scaled, rotated with the table entries at index 0, offset by the object's
 * position and placed through the camera. Then the scale grows by its velocity and the velocity
 * decays by a quarter. */
void obj_zoom_grow2_3494(struct Point1Obj *self)
{
    register struct Point1Obj *obj asm("r6") = self;
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 scale;
    s32 scaleVel;
    u32 *cursor;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    cursor = obj->data;
    scale = *cursor++;
    scaleVel = *cursor++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, cursor);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 0);
        y -= 0x400;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    cursor = obj->data;
    *cursor++ = scale;
    *cursor = scaleVel;
}

/* Effect update: draws 2 pieces that spread out (scale grows by a speed that slows to 4/5 each frame),
   put through a zero-angle turn around the x axis and lifted 4 pixels; state is 2 words in obj->data
   (scale, scale speed). */
void obj_zoom_grow2_3678(struct Point1Obj *obj)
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
        MODEL_ROTATE(y, z, 0);
        y -= 0x400;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 4) / 5;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set) and counts its age up, so the record's
 * 0x180 - age fields shrink every frame. State in obj->data: an untouched word,
 * the age, then the offset (x, y, z).
 */
void obj_point_shrink180_3858(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    u32 keepWord;
    u32 age;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    keepWord = *state++;
    age = *state++;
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
    age++;
    rec->unk4 = 0x180 - age;
    rec->unk6 = 0x180 - age;
    state = obj->data;
    *state++ = keepWord;
    *state = age;
}

/* Effect update: draws one sprite piece at the object's position plus an 8.8 fixed point offset (x mirrored
   when flag 0x80 is set) and shrinks the sprite from 1.5x by 1/256 per frame. obj->data holds a word that is
   kept as it is, the age, then the piece's offset (x, y, z). */
void obj_point_shrink180_3978(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    u32 keptWord;
    u32 age;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    keptWord = *state++;
    age = *state++;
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
    age++;
    rec->unk4 = 0x180 - age;
    rec->unk6 = 0x180 - age;
    state = obj->data;
    *state++ = keptWord;
    *state = age;
}

/*
 * Effect update: four sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a decaying velocity, rotated by a fixed yaw (angle 32)
 * and pitch (angle 64), then drawn around the object (mirrored in X when
 * flag 0x80 is set). The record's 0x180 - age fields shrink every frame.
 */
void obj_zoom_spin4_3a98(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 zoom;
    s32 zoomVel;
    u32 age;
    struct PartObj *rec;
    u32 *state;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    zoom = *state++;
    zoomVel = *state++;
    age = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 32);
        MODEL_ROTATE(y, z, 64);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 3) / 4;
    age++;
    rec->unk4 = 0x180 - age;
    rec->unk6 = 0x180 - age;
    state = obj->data;
    *state++ = zoom;
    *state++ = zoomVel;
    *state = age;
}

/* Effect update: draws 2 pieces that spread out (scale grows by a speed that slows to 3/4 each frame),
   put through the x-axis rotation with angle 0 (no tilt); state is 2 words in obj->data (scale,
   scale speed), followed by each piece's offset (x, y, z). */
void obj_zoom_grow2_3d00(struct Point1Obj *obj)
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
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 0);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 fixed point offset
   (x mirrored when flag 0x80 is set), with no scaling. obj->data holds a word that is written back
   unchanged, then the piece's offset (x, y, z). */
void obj_point_fixed_3ed8(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    u32 first;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    first = *state++;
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
    state = obj->data;
    *state = first;
}

// Places the one point in the object's data (an 8.8 offset after a header word, mirrored when the
// object is flipped) at the object's position, through the camera. The header word is written back
// unchanged.
void obj_point_fixed_3fd8(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *data;
    u32 header;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    header = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    data = obj->data;
    *data = header;
}

// Same as obj_point_fixed_3fd8: places the one point in the object's data (an 8.8 offset after a
// header word, mirrored when the object is flipped) at the object's position, through the camera.
// The header word is written back unchanged.
void obj_point_fixed_40d8(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *data;
    u32 header;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    header = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    data = obj->data;
    *data = header;
}

// Places the one point in the object's data (an 8.8 offset after a header word, mirrored when the
// object is flipped) at the object's position, through the camera. The header word is written back
// unchanged. Same code as obj_point_fixed_3fd8.
void obj_point_fixed_41d8(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *data;
    u32 header;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    header = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    data = obj->data;
    *data = header;
}

/* Effect update: draws 5 pieces that spread out (scale grows by a speed that slows to 3/4 each frame),
   tilted by 42/256 of a turn around the x axis and lifted 4 pixels; state is 2 words in obj->data
   (scale, scale speed), followed by each piece's offset (x, y, z). */
void obj_zoom_tilt5_42d8(struct Point1Obj *obj)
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
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 42);
        y -= 0x400;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

void obj_zoom_spin5_44b8(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 rise;
    s32 frames;
    s32 spinAngle;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    u32 *state;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    rise = *state++;
    frames = *state++;
    spinAngle = *state++;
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
        MODEL_ROTATE(x, y, spinAngle);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 4) / 5;
    rise += frames;
    frames++;
    spinAngle += 6;
    /* the sprite's height and its scale (0x100 down to 0x100 - rise) follow rise */
    rec->unkC = ((obj->flags & 0x80) ? -rise : rise) / 8 << 8;
    rec->unk4 = 0x100 - rise;
    rec->unk6 = 0x100 - rise;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state++ = rise;
    *state++ = frames;
    *state = spinAngle;
}

/* Effect update: draws 5 pieces that grow (scale grows by scaleSpeed, which drops to 4/5 each frame),
   tilt around the x axis, turn around the y axis and spin around the z axis (spinAngle, +6 a frame).
   Then the sprite lifts and shrinks with rise (rise and frames count up each frame).
   State in obj->data: 5 header words (scale, scaleSpeed, rise, frames, spinAngle), then x, y, z per piece. */
void obj_zoom_spin5_4794(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 rise;
    s32 frames;
    s32 spinAngle;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    u32 *state;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    rise = *state++;
    frames = *state++;
    spinAngle = *state++;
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
        MODEL_ROTATE(x, y, spinAngle);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 4) / 5;
    rise += frames;
    frames++;
    spinAngle += 6;
    /* the sprite's height and its scale (0x180 down to 0x180 - rise) follow rise */
    rec->unkC = ((obj->flags & 0x80) ? -rise : rise) / 8 << 8;
    rec->unk4 = 0x180 - rise;
    rec->unk6 = 0x180 - rise;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state++ = rise;
    *state++ = frames;
    *state = spinAngle;
}

/* Effect update: draws 6 pieces that spread out (scale grows by scaleSpeed, which slows to 5/6 each
 * frame). Each piece is tipped by 48/256 of a turn around the x axis, turned by 82/256 around the y
 * axis and spun by spin around the z axis, then drawn at the object's position (mirrored when flags
 * bit 7 is set). The record's sprite angle and scale follow progress, which speeds up each frame.
 * State is 5 words in obj->data (scale, scaleSpeed, progress, progressStep, spin), then each piece's
 * offset (x, y, z). */
void obj_zoom_spin6_4a70(struct Point1Obj *obj)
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
    for (i = 0; i < 6; i++)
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
    scaleSpeed = (scaleSpeed * 5) / 6;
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

/* Effect update: draws one sprite piece at the object's position plus an 8.8 fixed point offset (x mirrored
   when flag 0x80 is set) and shrinks the sprite from normal size by 1/256 per frame. obj->data holds the
   age, then the piece's offset (x, y, z). */
void obj_point_shrink_4d4c(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    u32 age;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    age = *state++;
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
    age++;
    rec->unk4 = 0x100 - age;
    rec->unk6 = 0x100 - age;
    state = obj->data;
    *state = age;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// flag 0x80 is set) and shrinks the sprite by one more 1/256 step each frame (scale 0x100 - frames).
// State in obj->data: the frame count, then the piece's x, y, z.
void obj_point_shrink_4e60(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    u32 frames;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    frames = *state++;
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
    frames++;
    rec->unk4 = 0x100 - frames;
    rec->unk6 = 0x100 - frames;
    state = obj->data;
    *state = frames;
}

#define OBJ_FLAG_FLIP_X 0x80 /* the piece offsets are mirrored in x */
#define TILT_ANGLE 16       /* the tilt around the x axis, in 1/256 turns */
#define TURN_ANGLE 48       /* the turn around the z axis, in 1/256 turns */

/* Effect update: draws one sprite piece at the object's position plus an 8.8 fixed point offset (x mirrored
   when flag 0x80 is set) and shrinks the sprite from 1.5x by 1/256 per frame. obj->data holds the age,
   then the piece's offset (x, y, z). */
void obj_point_shrink180_4f74(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    u32 age;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    age = *state++;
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
    age++;
    rec->unk4 = 0x180 - age;
    rec->unk6 = 0x180 - age;
    state = obj->data;
    *state = age;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// flag 0x80 is set) and shrinks the sprite from 1.5x by one more 1/256 step each frame (scale
// 0x180 - frames). State in obj->data: the frame count, then the piece's x, y, z.
void obj_point_shrink180_5088(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    u32 frames;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    frames = *state++;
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
    frames++;
    rec->unk4 = 0x180 - frames;
    rec->unk6 = 0x180 - frames;
    state = obj->data;
    *state = frames;
}

/*
 * Draws 1 sprite. obj->data holds a frame count, then one x/y/z point (8.8 fixed) that is mirrored
 * when the object is flipped, offset by the object's position and placed on screen through the
 * camera. Each frame the count goes up and the record's x and y scale (unk4/unk6) are set to
 * 0x200 - count, so the sprite shrinks from twice its size.
 */
void obj_point_shrink200_519c(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *data;
    u32 frame;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    frame = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    frame++;
    rec->unk4 = 0x200 - frame;
    rec->unk6 = 0x200 - frame;
    data = obj->data;
    *data = frame;
}

/* Effect update: draws one sprite piece at the object's position plus an 8.8 fixed point offset (x mirrored
   when flag 0x80 is set) and shrinks the sprite from 2x by 1/256 per frame. obj->data holds the age,
   then the piece's offset (x, y, z). */
void obj_point_shrink200_52b0(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    u32 age;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    age = *state++;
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
    age++;
    rec->unk4 = 0x200 - age;
    rec->unk6 = 0x200 - age;
    state = obj->data;
    *state = age;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored
   when flag 0x80 is set), at a fixed size. obj->data holds the piece's offset (x, y, z). */
void obj_point_fixed_53c4(struct Point1Obj *obj)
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

    state = obj->data;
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
}

/*
 * Draws 1 sprite. obj->data holds a frame count, then one x/y/z point (8.8 fixed) that is mirrored
 * when the object is flipped, offset by the object's position and placed on screen through the
 * camera. Each frame the count goes up and the record's unk4/unk6 (x/y size) are set to
 * 0x180 - count and 0x100 - count, so the sprite shrinks from a wide start.
 */
void obj_point_shrink_wide_54b8(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *data;
    u32 frame;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    frame = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    frame++;
    rec->unk4 = 0x180 - frame;
    rec->unk6 = 0x100 - frame;
    data = obj->data;
    *data = frame;
}

// Effect update: four sprite pieces spin about the vertical axis, tilt and turn in 3D, and are drawn
// around the object's position (mirrored in x with OBJ_FLAG_FLIP_X). The whole effect zooms out: its
// scale and shrink step grow each frame and its angle keeps spinning. obj->data holds, in order,
// scale, scaleSpeed, shrink, shrinkSpeed and spin, then the four pieces' offsets (x, y, z).
void obj_zoom_spin4_55d0(struct Point1Obj *obj)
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
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, TILT_ANGLE);
        MODEL_ROTATE(x, y, TURN_ANGLE);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    rec->unkC = ((obj->flags & OBJ_FLAG_FLIP_X) ? -shrink : shrink) / 8 << 8;
    rec->unk4 = 0x140 - shrink;
    rec->unk6 = 0x140 - shrink;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

/*
 * Draws 6 sprites that zoom out and spin. obj->data holds a scale, its growth per frame and a turn
 * angle (256 to a turn), then 6 x/y/z points. Each point is scaled by scale/256, turned about the
 * vertical axis, tilted by 12/256 of a turn, mirrored when the object is flipped, offset by the
 * object's position and placed on screen through the camera. Each frame the scale grows by its
 * growth, which shrinks to 3/4, and the angle advances by 3.
 */
void obj_zoom_tilt6_58c0(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleVel;
    s32 angle;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    u32 *data;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    angle = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 6; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    angle += 3;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = angle;
}
