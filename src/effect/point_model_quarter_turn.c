/* Zoom bursts turned by a quarter turn, and rings of sprites that spin and shrink. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/point_obj.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/ram_routines.h"
#include "structs.h"
#include "effect/point_model.h"
#include "effect/point_model_quarter_turn.h"
#include "struct/part_obj.h"
#include "struct/model_point.h"
#include "globals.h"

/* Effect update: draws 6 pieces that spread out (scale grows by a slowing speed), spin around the
   vertical axis, are tilted by a fixed angle (12/256) and fall with gravity; state is 5 words in obj->data. */
void obj_zoom_fall6_0a80(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 scale;
    s32 scaleSpeed;
    s32 yaw;
    s32 yOffset;
    s32 ySpeed;
    u32 *state;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    yaw = *state++;
    yOffset = *state++;
    ySpeed = *state++;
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
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 12);
        y += yOffset;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed -= 0x14;
    yaw += 1;
    yOffset += ySpeed;
    ySpeed += 0x60;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state++ = yaw;
    *state++ = yOffset;
    *state = ySpeed;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   are tipped over by a quarter turn (64/256) around the x axis, spin in the screen plane (around the
   z axis) and are drawn 16 px higher; state is 3 words in obj->data (scale, scale speed, spin). */
void obj_zoom_quarter_spin8_0d14(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    u32 *state;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    spin = *state++;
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);
        y -= 0x1000;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    spin += 3;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state = spin;
}

/*
 * Draws a ring of 8 sprites facing the camera. obj->data holds the ring's scale, scale velocity
 * and spin angle, then 8 x/y/z points. Each point is scaled by scale/256, tipped a quarter turn
 * (64/256) about the x axis so the ring stands upright, spun about the view axis by the spin
 * angle, raised by 16 px, mirrored when the object is flipped, offset by the object's position
 * and placed on screen through the camera. Afterwards the scale springs: it grows by its
 * velocity, which is pulled back by 1/128 of the scale, and the ring spins on by 4.
 */
void obj_zoom_quarter_spin8_0f78(struct PointObj *obj)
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);
        y -= 0x1000;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleVel;
    scaleVel -= scale / 0x80;
    spin += 4;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/* Zoom burst at 8 model points: each frame the scale grows by its speed, which is pulled back
   by scale / 0x80; the points spin about the vertical axis, tilt towards the camera by a fixed
   angle (table index 12) and rise by the spin angle. */
void obj_zoom_tilt_rise8_11dc(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    u32 *words;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    scale = *words++;
    scaleSpeed = *words++;
    spin = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 12);
        y += spin;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed -= scale / 0x80;
    spin += 4;
    words = obj->data;
    *words++ = scale;
    *words++ = scaleSpeed;
    *words = spin;
}

/* Effect update: draws 10 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped a quarter turn (64/256) around the x axis and lifted 16 pixels; state is 2 words in obj->data
   (scale, scale speed). */
void obj_zoom_quarter10_1440(struct PointObj *obj)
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
    for (i = 0; i < 10; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(y, z, 64);
        y -= 0x1000;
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

/* Draws a ten-point sprite object that zooms and tilts. data[0] is its zoom (8.8 fixed point) and
 * data[1] the zoom's speed. Each point is scaled, rotated with the table entries at index 12 (the
 * tilt), lowered by 0x800, offset by the object's position and placed through the camera. Then the
 * zoom grows by its speed and the speed decays by an eighth. */
void obj_zoom_tilt10_1620(struct PointObj *self)
{
    register struct PointObj *obj asm("r6") = self;
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 zoom;
    s32 speed;
    u32 *cursor;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    cursor = obj->data;
    zoom = *cursor++;
    speed = *cursor++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 10; i++)
    {
        MODEL_READ_POINT(x, y, z, cursor);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += speed;
    speed = (speed * 7) / 8;
    cursor = obj->data;
    *cursor++ = zoom;
    *cursor = speed;
}

/*
 * Draws 8 sprites in a ring that spins and shrinks away. obj->data holds a scale, its shrink speed
 * and a spin angle (256 to a turn), then 8 x/y/z points. Each point is scaled by scale/256, tipped
 * a quarter turn so the ring lies flat, spun in the screen plane by the angle, lifted 16 pixels,
 * mirrored when the object is flipped, offset by the object's position and placed on screen
 * through the camera. Each frame the scale drops by the speed, which grows by 0x20, and the angle
 * advances by 3.
 */
void obj_zoom_quarter_spin8_1804(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 scale;
    s32 shrinkSpeed;
    s32 angle;
    u32 *data;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    scale = *data++;
    shrinkSpeed = *data++;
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
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, angle);
        y -= 0x1000;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale -= shrinkSpeed;
    shrinkSpeed += 0x20;
    angle += 3;
    data = obj->data;
    *data++ = scale;
    *data++ = shrinkSpeed;
    *data = angle;
}

// Eight-point object that shrinks ever faster while it turns: each point is zoomed (8.8 fixed point),
// turned around the vertical axis by `yaw` (a table angle), tilted by the fixed angle 12, shifted
// along y by the yaw itself and drawn at the object (mirrored when flags bit 7 is set). Every frame
// the zoom drops by a speed that grows by 0x20, and the yaw turns by 3.
void obj_zoom_tilt_rise8_1a5c(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 zoom;
    s32 shrinkVel;
    s32 yaw;
    u32 *words;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    zoom = *words++;
    shrinkVel = *words++;
    yaw = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, yaw);
        MODEL_ROTATE(y, z, 12);
        y += yaw;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom -= shrinkVel;
    shrinkVel += 0x20;
    yaw += 3;
    words = obj->data;
    *words++ = zoom;
    *words++ = shrinkVel;
    *words = yaw;
}
