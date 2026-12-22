/* Fixed-point zoom bursts that accelerate, grow and fall. */

#include "global.h"
#include "struct/obj_list_head.h"
#include "struct/model_point.h"
#include "struct/oam_node.h"
#include "point1_obj.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "effect/point_model.h"
#include "effect/point_model_zoom_accel.h"
#include "globals.h"

// Zoom burst at 5 model points: each frame the zoom grows, the sprite shrinks and spins faster,
// and the shrink speed accelerates.
void obj_zoom_fixed5_size100_8254(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 zoom;
    s32 zoom_speed;
    s32 shrink;
    s32 shrink_speed;
    struct PartObj *sprite;
    u32 *words;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    zoom = *words++;
    zoom_speed = *words++;
    shrink = *words++;
    shrink_speed = *words++;
    sprite = obj->rec;
    oam = sprite->model;
    rowCount = block_flag_byte(sprite);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 38);
        MODEL_ROTATE(y, z, 32);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoom_speed;
    zoom_speed = (zoom_speed * 4) / 5;
    shrink += shrink_speed;
    shrink_speed++;
    sprite->unkC = ((obj->flags & 0x80) ? -shrink : shrink) / 8 << 8;
    sprite->unk4 = 0x100 - shrink;
    sprite->unk6 = 0x100 - shrink;
    words = obj->data;
    *words++ = zoom;
    *words++ = zoom_speed;
    *words++ = shrink;
    *words = shrink_speed;
}

/* Draws a five-point model that spins while it zooms in or out: each point is scaled by scale, turned
   by spin and tilted by a fixed angle, then placed at the object's position as an OAM point. The
   zoom and spin state advances each frame and is written back to obj->data; the record's size fields
   follow the growing size. */
void obj_zoom_spin5_size200_84cc(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 size;
    s32 counter;
    s32 spin;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    u32 *cursor;

    cursor = obj->data;
    scale = *cursor++;
    scaleSpeed = *cursor++;
    size = *cursor++;
    counter = *cursor++;
    spin = *cursor++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 5; i++)
    {
        MODEL_READ_POINT(x, y, z, cursor);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 3) / 4;
    size += counter;
    counter++;
    spin += 6;
    rec->unkC = ((obj->flags & 0x80) ? -size : size) / 8 << 8;
    rec->unk4 = 0x200 - size;
    rec->unk6 = 0x200 - size;
    cursor = obj->data;
    *cursor++ = scale;
    *cursor++ = scaleSpeed;
    *cursor++ = size;
    *cursor++ = counter;
    *cursor = spin;
}

// Zoom burst at 6 model points: the scale grows by scaleSpeed each frame while the speed
// decays to 4/5 of itself, the points spin around the vertical axis and tip over, and the
// sprite shrinks once the tenth frame has passed.
void obj_zoom_spin6_shrink_8754(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 spriteScale;
    s32 spin;
    s32 counter;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    u32 *state;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    spriteScale = *state++;
    spin = *state++;
    counter = *state++;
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
        MODEL_ROTATE(y, z, 32);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 4) / 5;
    spin += 6;
    rec->unk4 = spriteScale;
    rec->unk6 = spriteScale;
    counter++;
    if (counter > 10)
    {
        spriteScale -= 0x20;
    }
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state++ = spriteScale;
    *state++ = spin;
    *state = counter;
}

// Zoom-spin effect: draws the sprite at the 6 model points, each turned by the spin angle (which grows every
// frame) and tilted back by a fixed angle; the zoom eases out, and after 10 frames the sprite shrinks.
// State words: zoom, zoom_speed, size, spin, counter.
void obj_zoom_spin6_shrink_89c0(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 zoom;
    s32 zoom_speed;
    s32 size;
    s32 spin;
    s32 counter;
    struct PartObj *sprite;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    u32 *words;

    words = obj->data;
    zoom = *words++;
    zoom_speed = *words++;
    size = *words++;
    spin = *words++;
    counter = *words++;
    sprite = obj->rec;
    oam = sprite->model;
    rowCount = block_flag_byte(sprite);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 6; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);

    zoom += zoom_speed;
    zoom_speed = (zoom_speed * 7) / 8;
    spin += 6;
    sprite->unk4 = size;
    sprite->unk6 = size;
    counter++;
    if (counter > 10)
    {
        size -= 0x20;
    }
    words = obj->data;
    *words++ = zoom;
    *words++ = zoom_speed;
    *words++ = size;
    *words++ = spin;
    *words = counter;
}

// Zoom and spin burst at 6 model points: the zoom grows while its speed decays, the sprite spins,
// and after 10 frames it starts to shrink.
void obj_zoom_spin6_shrink_8c30(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 zoom;
    s32 zoom_speed;
    s32 size;
    s32 spin;
    s32 frame;
    struct PartObj *sprite;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    u32 *words;

    words = obj->data;
    zoom = *words++;
    zoom_speed = *words++;
    size = *words++;
    spin = *words++;
    frame = *words++;
    sprite = obj->rec;
    oam = sprite->model;
    rowCount = block_flag_byte(sprite);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 6; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoom_speed;
    zoom_speed = (zoom_speed * 10) / 11;
    spin += 6;
    sprite->unk4 = size;
    sprite->unk6 = size;
    frame++;
    if (frame > 10)
    {
        size -= 0x20;
    }
    words = obj->data;
    *words++ = zoom;
    *words++ = zoom_speed;
    *words++ = size;
    *words++ = spin;
    *words = frame;
}

// Zoom burst at 6 model points: each frame the scale grows by its speed and the speed falls
// to 16/17 of itself, the points spin around the vertical axis and tip over an eighth of a turn,
// and after 20 frames the sprite shrinks by 0x20 a frame.
void obj_zoom_spin6_shrink_8ea0(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 spriteScale;
    s32 spin;
    s32 frames;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;
    u32 *words;

    words = obj->data;
    scale = *words++;
    scaleSpeed = *words++;
    spriteScale = *words++;
    spin = *words++;
    frames = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    /* each point: its offset (x, y, z) follows the header words */
    for (i = 0; i < 6; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, spin);
        MODEL_ROTATE(y, z, 32);
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 16) / 17;
    spin += 3;
    rec->unk4 = spriteScale;
    rec->unk6 = spriteScale;
    frames++;
    if (frames > 20)
    {
        spriteScale -= 0x20;
    }
    words = obj->data;
    *words++ = scale;
    *words++ = scaleSpeed;
    *words++ = spriteScale;
    *words++ = spin;
    *words = frames;
}

// Six-point object that grows and falls: each point is zoomed (8.8 fixed point), tilted by the
// fixed table angle 12, shifted by the x offset and the fall height and drawn at the object
// (mirrored when flags bit 7 is set). Every frame the zoom grows by 2.0, gravity speeds up the
// fall, and the record's size (0xA0 - shrink) shrinks ever faster.
void obj_zoom_fixed6_accel_910c(struct Point1Obj *obj)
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
    s32 size;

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
    for (i = 0; i < 6; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
        x += offsetX;
        y += fallY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += 0x200;
    fallY += fallVel;
    fallVel += 0x60; // gravity
    shrink += shrinkSpeed;
    shrinkSpeed++;
    size = 0xA0 - shrink;
    rec->unk4 = size;
    rec->unk6 = size;
    words = obj->data;
    *words++ = zoom;
    *words++ = shrink;
    *words++ = shrinkSpeed;
    *words++ = offsetX;
    *words++ = fallY;
    *words = fallVel;
}

// Ten-point object that grows and falls: each point is zoomed (8.8 fixed point), tilted by the
// fixed table angle 12, lowered by the fall height and drawn at the object (mirrored when flags
// bit 7 is set). Every frame the zoom grows by 4.0, gravity speeds up the fall, and the record's
// size (0x140 - shrink) shrinks ever faster.
void obj_zoom_fixed10_accel_9304(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 zoom;
    s32 shrink;
    s32 shrinkSpeed;
    s32 fallY;
    s32 fallVel;
    struct PartObj *rec;
    u32 *words;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    // State: five words in obj->data, followed by the points.
    words = obj->data;
    zoom = *words++;
    shrink = *words++;
    shrinkSpeed = *words++;
    fallY = *words++;
    fallVel = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 10; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 12);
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
    rec->unk4 = 0x140 - shrink;
    rec->unk6 = 0x140 - shrink;
    words = obj->data;
    *words++ = zoom;
    *words++ = shrink;
    *words++ = shrinkSpeed;
    *words++ = fallY;
    *words = fallVel;
}
