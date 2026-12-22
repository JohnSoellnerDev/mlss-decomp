/* Bouncing zoom models and spinning scroll, offset and zoom-turn point models. */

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
#include "effect/point_model_bounce_turn.h"
#include "globals.h"

// Four-point object that bounces like a ball: each point is zoomed (8.8 fixed point), turned by the
// fixed table angles 40 (around the vertical axis) and 16 (tilt), lifted by the bounce height and
// drawn at the object (mirrored when flags bit 7 is set). Every frame gravity pulls the bounce
// down; each landing halves the zoom speed, weakens the rebound and slows the spin, whose angle
// goes into rec->unkC.
void zoom_bounce_94fc(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 zoom;
    s32 zoomVel;
    s32 bounceY;
    s32 bounceVel;
    s32 rebound;
    s32 spin;
    s32 spinSpeed;
    struct PartObj *rec;
    u32 *words;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    zoom = *words++;
    zoomVel = *words++;
    bounceY = *words++;
    bounceVel = *words++;
    rebound = *words++;
    spin = *words++;
    spinSpeed = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, 40);
        MODEL_ROTATE(y, z, 16);
        y += bounceY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    bounceY += bounceVel;
    bounceVel += 0x60; // gravity
    if (bounceY > 0)
    {
        // Landed: bounce back up, weaker each time.
        zoomVel = zoomVel / 2;
        bounceY = 0;
        rebound += 2;
        if (rebound > 0)
        {
            rebound = 0;
        }
        bounceVel = rebound << 8;
        spinSpeed -= 2;
        if (spinSpeed < 0)
        {
            spinSpeed = 0;
        }
    }
    spin += spinSpeed;
    rec->unkC = ((obj->flags & 0x80) ? -spin : spin) << 8;
    rec->unk4 = 0x172;
    rec->unk6 = 0x172;
    words = obj->data;
    *words++ = zoom;
    *words++ = zoomVel;
    *words++ = bounceY;
    *words++ = bounceVel;
    *words++ = rebound;
    *words++ = spin;
    *words = spinSpeed;
}

/* A four-point model that grows, falls and bounces while spinning. Its state is seven words
   in obj->data (scale, scale speed, bounce height and velocity, rebound, spin, spin speed),
   followed by the points. Each point is scaled, turned by two fixed angles (table index 40
   about the vertical axis, 16 about the horizontal one), dropped by the bounce, mirrored
   when flags bit 7 is set, and placed. Each bounce halves the growth, takes 2 off the rebound
   and the spin speed. */
void zoom_bounce_97bc(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 scale;
    s32 scaleSpeed;
    s32 bounceY;
    s32 bounceVel;
    s32 rebound;
    s32 spin;
    s32 spinSpeed;
    struct PartObj *rec;
    u32 *words;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    scale = *words++;
    scaleSpeed = *words++;
    bounceY = *words++;
    bounceVel = *words++;
    rebound = *words++;
    spin = *words++;
    spinSpeed = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, scale);
        MODEL_ROTATE(z, x, 40);
        MODEL_ROTATE(y, z, 16);
        y += bounceY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    scale += scaleSpeed;
    bounceY += bounceVel;
    bounceVel += 0x60; /* gravity */
    if (bounceY > 0)
    {
        /* hit the ground */
        scaleSpeed = scaleSpeed / 2;
        bounceY = 0;
        rebound += 2;
        if (rebound > 0)
        {
            rebound = 0;
        }
        bounceVel = rebound << 8;
        spinSpeed -= 2;
        if (spinSpeed < 0)
        {
            spinSpeed = 0;
        }
    }
    spin += spinSpeed;
    rec->unkC = ((obj->flags & 0x80) ? -spin : spin) << 8; /* rotation */
    rec->unk4 = 0x172;
    rec->unk6 = 0x172;
    words = obj->data;
    *words++ = scale;
    *words++ = scaleSpeed;
    *words++ = bounceY;
    *words++ = bounceVel;
    *words++ = rebound;
    *words++ = spin;
    *words = spinSpeed;
}

/* Draws the object's spinning three-point shape and steps it on. The object data holds the height,
 * the yaw angle, then three points: each is scaled by 24, turned by the yaw around the vertical axis
 * and tilted by the fixed angle 12, then placed at the object's position with the camera offset. The
 * first point's OAM entries come from the record; the rest take the model context's free OAM list
 * (gModelCtx->oamCur), whose head is put back after the last point. Each call adds 0xB to the yaw and
 * takes 0x400 off the height. */
void spin_scroll_9a7c(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    u32 *data;
    s32 height;
    s32 angle;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    data = obj->data;
    height = *data++;
    angle = *data++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, data);
        x = x * 3 << 3;
        y = y * 3 << 3;
        z = z * 3 << 3;
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        y += height;
        x = obj->posX + x / 0x100;
        y = obj->posY + y / 0x100;
        z = obj->posZ + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    height -= 0x400;
    angle += 0xB;
    data = obj->data;
    *data++ = height;
    *data = angle;
}

/*
 * Draws the 4 sprites of a ring that spins in place at a fixed height: obj->data holds the ring's
 * height and spin angle (256 to a turn). Each point is scaled by 24, turned in the screen plane by
 * the angle, tipped by a fixed 12/256 turn, raised by the height, offset by the object's position
 * and placed on screen through the camera. Each frame the angle advances by 11.
 */
void spin_scroll_9c94(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    u32 *words;
    s32 height;
    s32 angle;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    height = *words++;
    angle = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        x = x * 3 << 3;
        y = y * 3 << 3;
        z = z * 3 << 3;
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        y += height;
        x = obj->posX + x / 0x100;
        y = obj->posY + y / 0x100;
        z = obj->posZ + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    angle += 0xB;
    words = obj->data;
    *words++ = height;
    *words = angle;
}

/*
 * Draws 4 sprites on a ring that spins and drifts: obj->data holds an x and a y offset that move the
 * ring away from the object, the spin angle (256 to a turn), then 4 x/y/z points. Each point is
 * scaled by 24, turned in the screen plane by the angle, tipped by a fixed 12/256 turn, shifted by
 * the offset, offset by the object's position and placed on screen through the camera. Each frame
 * the offsets grow by 0x300 and the angle advances by 11.
 */
void spin_offset_9ea4(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    u32 *words;
    s32 offX;
    s32 offY;
    s32 angle;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    offX = *words++;
    offY = *words++;
    angle = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        x = x * 3 << 3;
        y = y * 3 << 3;
        z = z * 3 << 3;
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        x += offX;
        y += offY;
        x = obj->posX + x / 0x100;
        y = obj->posY + y / 0x100;
        z = obj->posZ + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    angle += 0xB;
    offX += 0x300;
    offY += 0x300;
    words = obj->data;
    *words++ = offX;
    *words++ = offY;
    *words = angle;
}

/*
 * Draws 4 sprites on a ring that spins and drifts: obj->data holds an x and a y offset that move the
 * ring away from the object, the spin angle (256 to a turn), then 4 x/y/z points. Each point is
 * scaled by 24, turned in the screen plane by the angle, tipped by a fixed 12/256 turn, shifted by
 * the offset, offset by the object's position and placed on screen through the camera. Each frame
 * the offsets drop by 0x300 and the angle advances by 11.
 */
void spin_offset_a0cc(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    u32 *words;
    s32 offX;
    s32 offY;
    s32 angle;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    offX = *words++;
    offY = *words++;
    angle = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 4; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        x = x * 3 << 3;
        y = y * 3 << 3;
        z = z * 3 << 3;
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        x += offX;
        y += offY;
        x = obj->posX + x / 0x100;
        y = obj->posY + y / 0x100;
        z = obj->posZ + z / 0x100;
        model_point_to_screen(&x, &y, &z);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    angle += 0xB;
    offX -= 0x300;
    offY -= 0x300;
    words = obj->data;
    *words++ = offX;
    *words++ = offY;
    *words = angle;
}

/*
 * Draws the object's eight points turned 90 degrees about one axis and then tilted by about 115 degrees
 * (table angles 64 and 82), scaled by the zoom and shifted in x by `off`, and mirrored in x when flags
 * bit 7 is set. Then the zoom grows by zoom_step, which shrinks to 2/3 each frame, and off falls by 0x80.
 */
void zoom_turn_a2f8(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *words;
    s32 zoom;
    s32 zoomStep;
    s32 xOff;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    zoom = *words++;
    zoomStep = *words++;
    xOff = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 82);
        x += xOff;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomStep;
    zoomStep = (zoomStep * 2) / 3;
    xOff -= 0x80;
    rec->unk4 = 0x160;
    rec->unk6 = 0x160;
    words = obj->data;
    *words++ = zoom;
    *words++ = zoomStep;
    *words = xOff;
}

/* Zoom-turn object update. Each of the 8 points is scaled by the current zoom, tilted by the
 * two fixed table angles (64 and 82), moved by the object's position and placed as an OAM point.
 * Then the zoom grows by its velocity, the velocity decays and the x offset steps. */
void zoom_turn_a534(struct Point1Obj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    u32 *words;
    s32 zoom;
    s32 vel;
    s32 xOff;
    struct PartObj *rec;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    zoom = *words++;
    vel = *words++;
    xOff = *words++;
    rec = obj->rec;
    oam = rec->model;
    rowCount = block_flag_byte(rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 8; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(y, z, 64);
        MODEL_ROTATE(z, x, 82);
        x += xOff;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += vel;
    vel = (vel * 2) / 3;
    xOff -= 0x80;
    rec->unk4 = 0x140;
    rec->unk6 = 0x140;
    words = obj->data;
    *words++ = zoom;
    *words++ = vel;
    *words = xOff;
}
