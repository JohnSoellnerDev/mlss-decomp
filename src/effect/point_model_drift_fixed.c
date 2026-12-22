/* Single points and models that drift at a constant speed, fall or spin. */

#include "point1_obj.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "effect/point_model.h"
#include "effect/point_model_drift_fixed.h"
#include "globals.h"

/* One point that drifts at a constant speed, drawn at 3/4 size (record x/y scale 0xC0, 8.8).
 * State is 4 words in obj->data (offset x, speed x, offset y, speed y), then the point's 3 offset
 * words; the offsets grow by their speeds every frame. */
void obj_drift_point_ceac(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    struct PartObj *rec;
    u32 rowCount;
    s32 velX;
    s32 velY;
    u32 oamTaken;
    s32 i;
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
    rec->unk4 = 0xC0;
    rec->unk6 = 0xC0;
    state = obj->data;
    *state++ = offX;
    *state++ = velX;
    *state++ = offY;
    *state = velY;
}

/*
 * Effect update: draws 1 piece that drifts at a constant speed, its sprite at 3/4 size (scale
 * 0xC0). The offset in x and y grows by its speed every frame; flags bit 7 mirrors it in x.
 * State is 4 words in obj->data (x offset, x speed, y offset, y speed), then 3 words (x, y, z)
 * for the piece.
 */
void obj_drift_point_cfe0(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    struct PartObj *rec;
    u32 rowCount;
    s32 velX;
    s32 velY;
    u32 oamTaken;
    s32 i;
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
    rec->unk4 = 0xC0;
    rec->unk6 = 0xC0;
    state = obj->data;
    *state++ = offX;
    *state++ = velX;
    *state++ = offY;
    *state = velY;
}

/* One point that drifts at a constant speed, drawn at 3/4 size (record x/y scale 0xC0, 8.8).
 * State is 4 words in obj->data (offset x, speed x, offset y, speed y), then the point's 3 offset
 * words; the offsets grow by their speeds every frame. */
void obj_drift_point_d114(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    struct PartObj *rec;
    u32 rowCount;
    s32 velX;
    s32 velY;
    u32 oamTaken;
    s32 i;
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
    rec->unk4 = 0xC0;
    rec->unk6 = 0xC0;
    state = obj->data;
    *state++ = offX;
    *state++ = velX;
    *state++ = offY;
    *state = velY;
}

/*
 * Draws one sprite that drifts. obj->data holds a base x and its velocity, a base y and its
 * velocity, then one x/y/z point. The point is moved by the base, mirrored when the object faces
 * left, offset by the object's position and placed on screen through the camera at 3/4 scale. Each
 * frame the base moves by its velocity.
 */
void obj_drift_point_d248(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *data;
    struct PartObj *rec;
    u32 rowCount;
    s32 velX;
    s32 velY;
    u32 oamTaken;
    s32 i;
    s32 baseX;
    s32 baseY;

    data = obj->data;
    baseX = *data++;
    velX = *data++;
    baseY = *data++;
    velY = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x += baseX;
        y += baseY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    baseX += velX;
    baseY += velY;
    rec->unk4 = 0xC0; /* 3/4 scale */
    rec->unk6 = 0xC0;
    data = obj->data;
    *data++ = baseX;
    *data++ = velX;
    *data++ = baseY;
    *data = velY;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when the
// object faces left), with a drift added to the x offset that grows by a fixed speed every frame. The sprite
// is drawn at 0xC0/256 scale. State in obj->data: the x drift, its speed, then the piece's x, y, z.
void obj_drift_x_point_d37c(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *state;
    struct PartObj *rec;
    u32 rowCount;
    s32 driftSpeed;
    u32 oamTaken;
    s32 i;
    s32 driftX;

    state = obj->data;
    driftX = *state++;
    driftSpeed = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 1; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        x += driftX;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    driftX += driftSpeed;
    rec->unk4 = 0xC0;
    rec->unk6 = 0xC0;
    state = obj->data;
    *state++ = driftX;
    *state = driftSpeed;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// POINT1_OBJ_MIRRORED is set), at a constant sprite scale. State in obj->data: the sprite scale (8.8,
// used for x and y), then the piece's x, y, z.
void obj_sized_point_d494(struct Point1Obj *obj)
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
    u32 spriteScale;

    state = obj->data;
    spriteScale = *state++;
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
    rec->unk4 = spriteScale;
    rec->unk6 = spriteScale;
    state = obj->data;
    *state = spriteScale;
}

/*
 * Draws a 5-part sprite model that falls while it grows and shrinks: obj->data holds the
 * zoom (8.8 fixed point), the shrink and its speed (the parts' scale is 0xA0 minus the
 * shrink), an X offset, a drop and its speed, then the 5 parts' (x, y, z) offsets. Each
 * offset is zoomed, tilted about the X axis by angle 12, shifted by the X offset and the
 * drop, mirrored in X if obj->flags & 0x80, and placed as OAM at the object's position.
 * Each frame the zoom grows by 0x400, the drop speeds up by 0x60 and the shrink speed by 1.
 */
void obj_tilt_model5_d5a0(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *data;
    s32 zoom;
    s32 drop;
    s32 shrink;
    s32 shrink_speed;
    s32 x_offset;
    s32 drop_speed;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    zoom = *data++;
    shrink = *data++;
    shrink_speed = *data++;
    x_offset = *data++;
    drop = *data++;
    drop_speed = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        x = x_offset + x;
        y += drop;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += 0x400;
    drop += drop_speed;
    drop_speed += 0x60;
    shrink += shrink_speed;
    shrink_speed += 1;
    rec->unk4 = 0xA0 - shrink;
    rec->unk6 = 0xA0 - shrink;
    data = obj->data;
    *data++ = zoom;
    *data++ = shrink;
    *data++ = shrink_speed;
    *data++ = x_offset;
    *data++ = drop;
    *data = drop_speed;
}

// Five-point object that grows and falls: each point is zoomed (8.8 fixed point), tilted by the
// fixed table angle 12, shifted by the x offset and the fall height and drawn at the object
// (mirrored when flags bit 7 is set). Every frame the zoom grows by 4.0, gravity speeds up the
// fall, and the record's size (0xA0 - shrink) shrinks ever faster. Same code as the function above.
void obj_tilt_model5_d798(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *words;
    s32 zoom;
    s32 fall_y;
    s32 shrink;
    s32 shrink_speed;
    s32 offset_x;
    s32 fall_speed;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    // State: six words in obj->data, followed by the points.
    words = obj->data;
    zoom = *words++;
    shrink = *words++;
    shrink_speed = *words++;
    offset_x = *words++;
    fall_y = *words++;
    fall_speed = *words++;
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
        x = offset_x + x;
        y += fall_y;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += 0x400;
    fall_y += fall_speed;
    fall_speed += 0x60; // gravity
    shrink += shrink_speed;
    shrink_speed += 1;
    rec->unk4 = 0xA0 - shrink;
    rec->unk6 = 0xA0 - shrink;
    words = obj->data;
    *words++ = zoom;
    *words++ = shrink;
    *words++ = shrink_speed;
    *words++ = offset_x;
    *words++ = fall_y;
    *words = fall_speed;
}

/*
 * Effect update: four sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that shrinks ever faster, spun by a yaw angle that turns 8 steps a
 * frame, tilted by a fixed pitch (angle 12) and lifted by a Y offset that
 * rises 2 px a frame, then drawn around the object.
 */
void obj_spin_model4_d990(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 zoom;
    s32 shrinkSpeed;
    s32 angle;
    s32 liftY;
    u32 *state;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    zoom = *state++;
    shrinkSpeed = *state++;
    angle = *state++;
    liftY = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        y += liftY;
        x = obj->posX + x / 0x100;
        y = obj->posY + y / 0x100;
        z = obj->posZ + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom -= shrinkSpeed;
    shrinkSpeed += 0x28;
    angle += 8;
    liftY -= 0x200;
    state = obj->data;
    *state++ = zoom;
    *state++ = shrinkSpeed;
    *state++ = angle;
    *state = liftY;
}

/*
 * Draws a growing burst of 8 sprites. obj->data holds the burst's scale, scale velocity and
 * angle, then 8 x/y/z points. Each point is scaled by scale/256, rotated about the vertical
 * axis by the angle, tilted by a fixed angle (12/256 of a turn), mirrored when the object is
 * flipped, offset by the object's position and placed on screen through the camera.
 * Afterwards the burst grows by its velocity (which decays by 7/8); the angle stays the same.
 */
void obj_zoom_model8_dbf0(struct Point1Obj *obj)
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
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleVel;
    scaleVel = (scaleVel * 7) / 8;
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = angle;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   POINT1_OBJ_MIRRORED is set), raised by 8 px, at a fixed 0x1C0/0x100 scale. obj->data holds only the
   piece's offset (x, y, z); nothing changes from frame to frame. */
void obj_fixed_point_de6c(struct Point1Obj *obj)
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
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    rec->unk4 = 0x1C0;
    rec->unk6 = 0x1C0;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset, raised by
// 8 px (x mirrored when flag 0x80 is set), at twice the normal size. obj->data holds only the
// piece's offset (x, y, z).
void obj_fixed_point_df7c(struct Point1Obj *obj)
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
        y -= 0x800;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    rec->unk4 = 0x200; /* 2x scale */
    rec->unk6 = 0x200;
}

/*
 * Effect update: eight sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a decaying velocity (7/8 per frame), pitched by a fixed
 * angle 64 in the Y/Z plane, then spun in the X/Y plane by an angle that
 * advances by 3 every frame, and drawn around the object.
 */
void obj_perm_spin8_e08c(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 zoom;
    s32 zoomVel;
    s32 spin;
    u32 *state;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    zoom = *state++;
    zoomVel = *state++;
    spin = *state++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(x, y, spin);
        x = obj->posX + x / 0x100;
        y = obj->posY + y / 0x100;
        z = obj->posZ + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel = (zoomVel * 7) / 8;
    spin += 3;
    state = obj->data;
    *state++ = zoom;
    *state++ = zoomVel;
    *state = spin;
}
