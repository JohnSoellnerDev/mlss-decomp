/* Accelerating zoom bursts and zoom models turned by the object's angle. */

#include "point1_obj.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "effect/point_model.h"
#include "effect/point_model_accel_tilt.h"
#include "globals.h"

// Model of 9 points tilted about the X axis that flies off sideways. Each frame the zoom
// grows, the height (the OAM size is 0x140 minus it) and the Y offset rise with speeds that
// accelerate, and the X speed grows by 6; it is stored in the record facing the object's
// direction (flag 0x80). The data block holds the zoom, the height and its speed, the Y
// offset and its speed, the X speed, then the 9 model points (x, y, z).
void obj_accel_tilt9_e2c4(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *words;
    s32 zoom;
    s32 height;
    s32 height_speed;
    s32 offset_y;
    s32 offset_y_speed;
    s32 x_speed;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    zoom = *words++;
    height = *words++;
    height_speed = *words++;
    offset_y = *words++;
    offset_y_speed = *words++;
    x_speed = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 9; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y += offset_y;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);

    zoom += 0x400;
    offset_y += offset_y_speed;
    offset_y_speed += 0x60;
    height += height_speed;
    height_speed += 1;
    rec->unk4 = 0x140 - height;
    rec->unk6 = 0x140 - height;
    x_speed += 6;
    rec->unkC = (obj->flags & 0x80) ? -x_speed << 8 : x_speed << 8;

    words = obj->data;
    *words++ = zoom;
    *words++ = height;
    *words++ = height_speed;
    *words++ = offset_y;
    *words++ = offset_y_speed;
    *words = x_speed;
}

// Burst effect: draws the sprite at 9 model points, scaled by a growing zoom, tilted
// back by a fixed angle and falling; the sprite shrinks and spins faster each frame.
void obj_accel_tilt9_e4f0(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *words;
    s32 zoom;
    s32 shrink;
    s32 shrinkSpeed;
    s32 fall;
    s32 fallSpeed;
    s32 spin;
    struct PartObj *sprite;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    zoom = *words++;
    shrink = *words++;
    shrinkSpeed = *words++;
    fall = *words++;
    fallSpeed = *words++;
    spin = *words++;
    sprite = obj->rec;
    oam = sprite->model;
    rowCount = block_flag_byte(sprite);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 9; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y += fall;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);

    zoom += 0x400;
    fall += fallSpeed;
    fallSpeed += 0x60;
    shrink += shrinkSpeed;
    shrinkSpeed += 1;
    sprite->unk4 = 0x140 - shrink;
    sprite->unk6 = 0x140 - shrink;
    spin += 6;
    sprite->unkC = (obj->flags & 0x80) ? (-spin << 8) : (spin << 8);

    words = obj->data;
    *words++ = zoom;
    *words++ = shrink;
    *words++ = shrinkSpeed;
    *words++ = fall;
    *words++ = fallSpeed;
    *words = spin;
}

// Angle zoom: draws the sprite at the 4 model points, turned by the object's yaw and tilted back
// by a fixed angle. The zoom grows each frame while its speed decays.
void obj_angle_zoom4_e71c(struct Point1Obj *obj)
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

// Zoom effect: draws the sprite at the 4 model points, each turned by the object's yaw and tilted back
// by a fixed angle; the zoom eases out and the yaw is kept. State words: zoom, zoom_speed, yaw.
void obj_angle_zoom4_e998(struct Point1Obj *obj)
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

    // Ease the zoom out and keep the sprite at 2x (0x200).
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->unk4 = 0x200;
    sprite->unk6 = 0x200;
    words = obj->data;
    *words++ = zoom;
    *words++ = zoomSpeed;
    *words = yaw;
}

/*
 * Draws a growing burst of 8 sprites. obj->data holds the burst's scale, scale velocity and
 * angle, then 8 x/y/z points. Each point is scaled by scale/256, rotated about the vertical
 * axis by the angle, tilted by a fixed angle (12/256 of a turn), mirrored when the object is
 * flipped, offset by the object's position and placed on screen through the camera.
 * Afterwards the burst grows by its velocity (which decays by 7/8); the angle stays the same.
 */
void obj_angle_zoom8_ec14(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleVel;
    s32 angle;
    struct PartObj *rec;
    u32 *data;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    angle = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 8; i++)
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
    scaleVel = (scaleVel * 7) / 8;
    rec->unk4 = 0x100;
    rec->unk6 = 0x100;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = angle;
}

/* Effect update: draws 12 pieces that spread out (scale grows by a speed that slows to 9/10 each frame),
   turned 16/256 around the vertical axis and tipped 12/256 around the x axis, with sprites at
   1.25x size; state is 2 words in obj->data (scale, scale speed). */
void obj_turn_zoom12_ee84(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    s32 scale;
    s32 scaleSpeed;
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
    /* each piece: its offset (x, y, z) follows the state words */
    for (i = 0; i < 12; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, 16);
        MODEL_ROTATE(y, z, 12);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 9) / 10;
    rec->unk4 = 0x140;
    rec->unk6 = 0x140;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws 12 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped a sixteenth of a turn (16/256) around the x axis, with the sprites drawn at double size; state
   is 2 words in obj->data (scale, scale speed), followed by each piece's offset (x, y, z). */
void obj_rotx_zoom12_f0c0(struct Point1Obj *obj)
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
    for (i = 0; i < 12; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 16);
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

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * plus a drift (x, y) that moves by a constant speed every frame, at a fixed
 * scale of 0xEC. State in obj->data: drift x, drift y, speed x, speed y, then
 * the sprite's offset (x, y, z).
 */
void obj_drift_point_f2a4(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    s32 driftX;
    s32 driftY;
    s32 speedX;
    s32 speedY;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    driftX = *state++;
    driftY = *state++;
    speedX = *state++;
    speedY = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        x += driftX;
        y += driftY;
        x = obj->posX + x / 0x100;
        y = obj->posY + y / 0x100;
        z = obj->posZ + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    driftX += speedX;
    driftY += speedY;
    rec->unk4 = 0xEC;
    rec->unk6 = 0xEC;
    state = obj->data;
    *state++ = driftX;
    *state++ = driftY;
    *state++ = speedX;
    *state = speedY;
}

/*
 * Effect update (same as obj_drift_point_f2a4): draws one sprite at its 8.8
 * fixed-point offset from the object plus a drift (x, y) that moves by a
 * constant speed every frame, at a fixed scale of 0xEC. State in obj->data:
 * drift x, drift y, speed x, speed y, then the sprite's offset (x, y, z).
 */
void obj_drift_point_f3c4(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    s32 driftX;
    s32 driftY;
    s32 speedX;
    s32 speedY;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    driftX = *state++;
    driftY = *state++;
    speedX = *state++;
    speedY = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        x += driftX;
        y += driftY;
        x = obj->posX + x / 0x100;
        y = obj->posY + y / 0x100;
        z = obj->posZ + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    driftX += speedX;
    driftY += speedY;
    rec->unk4 = 0xEC;
    rec->unk6 = 0xEC;
    state = obj->data;
    *state++ = driftX;
    *state++ = driftY;
    *state++ = speedX;
    *state = speedY;
}

// Five-point object that grows and falls: each point is zoomed (8.8 fixed point), tilted by the
// fixed table angle 12, shifted by the x offset and the fall height and drawn at the object
// (mirrored when flags bit 7 is set). Every frame the zoom grows by 4.0, gravity speeds up the
// fall, and the record's size (0xA0 - shrink) shrinks ever faster.
void obj_accel_tilt5_f4e4(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *words;
    s32 zoom;
    s32 shrink;
    s32 shrinkSpeed;
    s32 offsetX;
    s32 fallY;
    s32 fallVel;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    // State: six words in obj->data, followed by the points.
    words = obj->data;
    zoom = *words++;
    shrink = *words++;
    shrinkSpeed = *words++;
    offsetX = *words++;
    fallY = *words++;
    fallVel = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        x = offsetX + x;
        y += fallY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += 0x400;
    fallY += fallVel;
    fallVel += 0x60; // gravity
    shrink += shrinkSpeed;
    shrinkSpeed++;
    rec->unk4 = 0xA0 - shrink;
    rec->unk6 = 0xA0 - shrink;
    words = obj->data;
    *words++ = zoom;
    *words++ = shrink;
    *words++ = shrinkSpeed;
    *words++ = offsetX;
    *words++ = fallY;
    *words = fallVel;
}
