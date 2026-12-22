/* Gliding, sinking and falling-accelerating points, with spinning zoom bursts. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/model_point.h"
#include "struct/point1_obj.h"
#include "struct/point_obj.h"
#include "point1_obj.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "effect/point_model.h"
#include "effect/point_model_glide_sink.h"
#include "globals.h"

// Zoom and tilt: draws the sprite at the 4 model points, turned by the object's yaw and tilted
// back by a fixed angle. The zoom grows each frame while its speed decays.
void obj_zoom_tilt4_f6dc(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 zoom;
    s32 zoomSpeed;
    s32 yaw;
    struct PartObj *sprite;
    u32 *words;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    zoom = *words++;
    zoomSpeed = *words++;
    yaw = *words++;
    sprite = obj->rec;
    oam = sprite->model;
    rowCount = block_flag_byte(sprite);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->unk4 = 0x200;
    sprite->unk6 = 0x200;
    words = obj->data;
    *words++ = zoom;
    *words++ = zoomSpeed;
    *words = yaw;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset, shifted
// along x by a glide offset (the whole x offset is mirrored when flag 0x80 is set). The glide
// offset grows by a constant speed each frame. State in obj->data: the glide offset, its speed,
// then the piece's x, y, z.
void obj_glide_x_f958(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    u32 glide;
    u32 speed;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    glide = *state++;
    speed = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        x += glide;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    glide += speed;
    state = obj->data;
    *state++ = glide;
    *state = speed;
}

// One-point effect that shrinks: draws its sprite at the model's one point (8.8 fixed point
// offset from the object, mirrored when it faces left), and every frame the scale kept in
// obj->data drops by 0x20 (1/8) and becomes the sprite's X and Y scale.
void obj_sink_oam_fa68(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *words;
    u32 scale;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    // State: the scale word in obj->data, followed by the point.
    words = obj->data;
    scale = *words++;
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
    scale -= 0x20;
    rec->unk4 = scale;
    rec->unk6 = scale;
    words = obj->data;
    *words = scale;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored
// when the object is mirrored), then grows the sprite's scale by 4/256 each frame. State in
// obj->data: the scale, then the piece's x, y, z.
void obj_rise_oam_fb70(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    u32 scale;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    scale = *state++;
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
    scale += 4;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state = scale;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// POINT1_OBJ_MIRRORED is set), pushed down by a fall distance that grows with a speed accelerating by
// half a pixel (0x80) per frame. State in obj->data: the fall distance, its speed, then the piece's x, y, z.
void obj_fall_accel_fc78(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    u32 fall;
    u32 fallSpeed;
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
    fallSpeed += 0x80;
    state = obj->data;
    *state++ = fall;
    *state = fallSpeed;
}

/* FallObj.flags: the object faces left, so x offsets are mirrored. */
#define FALL_OBJ_MIRRORED 0x80

/*
 * Draws a sprite falling ever faster. obj->data holds a y offset, the fall speed and one x/y/z
 * point (24.8 fixed point): the point, shifted by the y offset, mirrored when the object is flipped
 * and offset by the object's position, is placed on screen through the camera. Afterwards the
 * y offset grows by the speed and the speed by 0x80 (half a pixel per frame).
 */
void obj_fall_accel_fd84(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *data;
    s32 yOffset;
    s32 speed;
    u32 rowCount;
    s32 i;
    u32 oamTaken;

    data = obj->data;
    yOffset = *data++;
    speed = *data++;
    oam = obj->rec->model;
    rowCount = block_flag_byte(obj->rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    yOffset += speed;
    speed += 0x80;
    data = obj->data;
    *data++ = yOffset;
    *data = speed;
}

/*
 * Draws a sprite drifting sideways ever faster. obj->data holds a y offset, the drift speed and
 * one x/y/z point (24.8 fixed point): the point, shifted by the y offset, mirrored when the
 * object is flipped and offset by the object's position, is placed on screen through the camera.
 * Afterwards the drift speed grows by 8 and goes to rec->unkC as x speed (negated when flipped).
 */
void obj_rec_x_drift_fe90(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *data;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    s32 drift;
    s32 yOffset;

    data = obj->data;
    yOffset = *data++;
    drift = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    drift += 8;
    rec->unkC = (obj->flags & 0x80) ? -drift << 8 : drift << 8;
    data = obj->data;
    *data++ = yOffset;
    *data = drift;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// FALL_OBJ_MIRRORED is set), pushed down by a fall distance that grows with a speed accelerating by
// half a pixel (0x80) per frame. State in obj->data: the fall distance, its speed, then the piece's x, y, z.
void obj_fall_accel_ffc0(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *state;
    s32 fall;
    s32 fallSpeed;
    u32 rowCount;
    s32 i;
    u32 oamTaken;

    state = obj->data;
    fall = *state++;
    fallSpeed = *state++;
    oam = obj->rec->model;
    rowCount = block_flag_byte(obj->rec);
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
    fallSpeed += 0x80;
    state = obj->data;
    *state++ = fall;
    *state = fallSpeed;
}

/*
 * Same as obj_fall_accel_fd84: draws a sprite falling ever faster. obj->data holds a y offset,
 * the fall speed and one x/y/z point (24.8 fixed point): the point, shifted by the y offset,
 * mirrored when the object is flipped and offset by the object's position, is placed on screen
 * through the camera. Afterwards the y offset grows by the speed and the speed by 0x80.
 */
void obj_fall_accel_00cc(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *data;
    s32 yOffset;
    s32 speed;
    u32 rowCount;
    s32 i;
    u32 oamTaken;

    data = obj->data;
    yOffset = *data++;
    speed = *data++;
    oam = obj->rec->model;
    rowCount = block_flag_byte(obj->rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    yOffset += speed;
    speed += 0x80;
    data = obj->data;
    *data++ = yOffset;
    *data = speed;
}

/*
 * Same as obj_rec_x_drift_fe90: draws a sprite drifting sideways ever faster. obj->data holds a
 * y offset, the drift speed and one x/y/z point (24.8 fixed point): the point, shifted by the
 * y offset, mirrored when the object is flipped and offset by the object's position, is placed
 * on screen through the camera. Afterwards the drift speed grows by 8 and goes to rec->unkC as
 * x speed (negated when flipped).
 */
void obj_rec_x_drift_01d8(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *data;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    s32 drift;
    s32 yOffset;

    data = obj->data;
    yOffset = *data++;
    drift = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    drift += 8;
    rec->unkC = (obj->flags & 0x80) ? -drift << 8 : drift << 8;
    data = obj->data;
    *data++ = yOffset;
    *data = drift;
}

/*
 * Draws a spinning burst of 8 sprites. obj->data holds the burst's scale, scale velocity and
 * spin angle, then 8 x/y/z points. Each point is scaled by scale/256, rotated about the
 * vertical axis by the spin angle, tilted by a fixed angle (12/256 of a turn), raised by 8 px,
 * mirrored when the object is flipped, offset by the object's position and placed on screen
 * through the camera. Afterwards the burst grows by its velocity (which decays by 7/8) and spins on.
 */
void obj_zoom_spin8_0308(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 scale;
    s32 scaleVel;
    s32 spin;
    u32 *data;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    spin = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleVel;
    scaleVel = (scaleVel * 7) / 8;
    spin += 0x12;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/*
 * Draws a spinning burst of 8 sprites. obj->data holds the burst's scale, scale velocity and
 * spin angle, then 8 x/y/z points. Each point is scaled by scale/256, rotated about the
 * vertical axis by the spin angle, tilted by a fixed angle (12/256 of a turn), mirrored when
 * the object is flipped, offset by the object's position and placed on screen through the
 * camera. Afterwards the burst grows by its velocity (which decays by 7/8) and spins on.
 */
void obj_zoom_spin8_0578(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleVel;
    s32 spin;
    struct PartObj *rec;
    u32 *data;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    spin = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleVel;
    scaleVel = (scaleVel * 7) / 8;
    spin += 0x12;
    rec->unk4 = 0x180;
    rec->unk6 = 0x180;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   spin around the vertical axis, are tilted by a fixed angle (12/256) and drawn 8 px higher;
   state is 3 words in obj->data (scale, scale speed, yaw). */
void obj_zoom_spin8_07fc(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 yaw;
    struct PartObj *rec;
    u32 *state;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    yaw = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    /* each i: its offset (x, y, z) follows the state words */
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    yaw += 0x12;
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state = yaw;
}
