/* Jumping and spinning point groups, and spring-turn point effects. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/part_obj.h"
#include "struct/point_obj.h"
#include "struct/obj_list_head.h"
#include "structs.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "effect/point_model.h"
#include "effect/point_model_jump_spring.h"
#include "system/ram_routines.h"
#include "struct/model_point.h"
#include "globals.h"

// Eight-point object that spreads out while it turns and falls: each point is zoomed (8.8 fixed
// point), turned around the vertical axis by `yaw` (a table angle), tilted by the fixed angle 12,
// lowered by the fall and drawn at the object (mirrored when flags bit 7 is set). Every frame the
// zoom grows by a speed that slows down by 0x14, the yaw turns by 1 and gravity (0x60) speeds up the fall.
void obj_jump_zoom_turn_points_1cb8(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 zoom;
    s32 zoomVel;
    s32 yaw;
    s32 fallY;
    s32 fallVel;
    u32 *words;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    words = obj->data;
    zoom = *words++;
    zoomVel = *words++;
    yaw = *words++;
    fallY = *words++;
    fallVel = *words++;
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
        y += fallY;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    zoom += zoomVel;
    zoomVel -= 0x14;
    yaw += 1;
    fallY += fallVel;
    fallVel += 0x60; // gravity
    words = obj->data;
    *words++ = zoom;
    *words++ = zoomVel;
    *words++ = yaw;
    *words++ = fallY;
    *words = fallVel;
}

/*
 * Draws 2 sprites on a ring that rises and turns: obj->data holds the height and the spin angle
 * (256 to a turn), then 2 x/y/z points. Each point is scaled by 24, turned in the screen plane by
 * the angle, tipped by a fixed 12/256 turn, lifted by the height, mirrored when the object is
 * flipped, offset by the object's position and placed on screen through the camera. Each frame the
 * height drops by 0x100 and the angle advances by 12.
 */
void obj_rise_turn_points_1f4c(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    struct PartObj *rec;
    s32 *words;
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
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, words);
        x = x * 3 << 3;
        y = y * 3 << 3;
        z = z * 3 << 3;
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        y += height;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    height -= 0x100;
    angle += 0xC;
    words = obj->data;
    *words++ = height;
    *words = angle;
}

void obj_grow_spin_points_2180(struct PointObj *obj)
{
    struct ModelPoint pt;
    u32 *words;
    s16 *new_var;
    struct PartObj *rec;
    s32 timer;
    u32 h;
    u32 saved;
    s32 i;
    s32 yaw;
    s32 *p1;
    s32 *p2;
    struct OamNode **pslot;
    s16 *cosYaw;
    s16 *sinYaw;
    s16 *cosTilt;
    s16 *sinTilt;
    s16 *cosSpin;
    s16 *sinSpin;
    s16 *sinTable;
    s32 x;
    s32 y;
    s32 z;
    s32 sy;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 t;
    s32 pos;
    s32 mask;

    words = obj->data;
    timer = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    h = block_flag_byte(rec);
    saved = 0;
    oam_list_rows_b(pt.oam, h);
    p1 = &pt.y;
    p2 = &pt.z;
    pslot = &pt.oam;
    yaw = timer * 2;
    mask = 0xFF;
    for (i = 0; i < 10; i++)
    {
        x = *words++;
        pt.x = x;
        y = *words++;
        pt.y = y;
        z = *words++;
        pt.z = z;
        t = (yaw + timer) * 0x20 + 0x800;
        x = (x * t) / 0x100;
        pt.x = x;
        sy = (y * t) / 0x100;
        pt.y = sy;
        z = (z * t) / 0x100;
        pt.z = z;
        /* turn around the vertical axis by timer * 2 */
        y = z;
        cosYaw = &gCosineTable[yaw & 0xFF];
        y = y * (*cosYaw / 0x40);
        sinTable = gSineTable;
        sinYaw = sinTable + (yaw & 0xFF);
        rz = (y - (*sinYaw / 0x40) * x) / 0x100;
        pt.z = rz;
        rx = (x * (*cosYaw / 0x40) + (*sinYaw / 0x40) * z) / 0x100;
        pt.x = rx;
        /* tilt by timer */
        t = sy;
        new_var = sinTable;
        cosTilt = &gCosineTable[mask & timer];
        t = t * (*cosTilt / 0x40);
        sinTilt = new_var + (mask & timer);
        y = rz;
        ry = (t - (*sinTilt / 0x40) * y) / 0x100;
        pt.y = ry;
        pt.z = (rz * (*cosTilt / 0x40) + (*sinTilt / 0x40) * sy) / 0x100;
        /* spin in the screen plane by timer / 4, then lift 8 pixels */
        t = rx;
        cosSpin = &gCosineTable[(timer / 4) & 0xFF];
        t = t * (*cosSpin / 0x40);
        sinSpin = new_var + ((timer / 4) & 0xFF);
        t = (t - (*sinSpin / 0x40) * ry) / 0x100;
        pt.x = t;
        pt.y = (ry * (*cosSpin / 0x40) + (*sinSpin / 0x40) * rx) / 0x100 - 0x800;

        if (obj->flags & 0x80)
        {
            x = obj->posX;
            pos = t;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x - pos;
        }
        else
        {
            x = obj->posX;
            pos = t;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, p1, p2, 0);
        oam_place_points(pslot, h, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!saved)
        {
            pt.oam = gModelCtx->oamCur;
            saved = 1;
        }
    }
    if (saved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    timer += 2;
    words = obj->data;
    *words = timer;
}

void obj_grow_spin_points_2428(struct PointObj *obj)
{
    struct ModelPoint pt;
    u32 *words;
    s16 *new_var;
    struct PartObj *rec;
    s32 timer;
    u32 h;
    u32 saved;
    s32 i;
    s32 yaw;
    s32 *p1;
    s32 *p2;
    struct OamNode **pslot;
    s16 *cosYaw;
    s16 *sinYaw;
    s16 *cosTilt;
    s16 *sinTilt;
    s16 *cosSpin;
    s16 *sinSpin;
    s16 *sinTable;
    s32 x;
    s32 y;
    s32 z;
    s32 sy;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 t;
    s32 pos;
    s32 mask;

    words = obj->data;
    timer = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    h = block_flag_byte(rec);
    saved = 0;
    oam_list_rows_b(pt.oam, h);
    p1 = &pt.y;
    p2 = &pt.z;
    pslot = &pt.oam;
    yaw = timer * 2;
    mask = 0xFF;
    for (i = 0; i < 8; i++)
    {
        x = *words++;
        pt.x = x;
        y = *words++;
        pt.y = y;
        z = *words++;
        pt.z = z;
        t = (yaw + timer) * 0x20 + 0x800;
        x = (x * t) / 0x100;
        pt.x = x;
        sy = (y * t) / 0x100;
        pt.y = sy;
        z = (z * t) / 0x100;
        pt.z = z;
        /* turn around the vertical axis by timer * 2 */
        y = z;
        cosYaw = &gCosineTable[yaw & 0xFF];
        y = y * (*cosYaw / 0x40);
        sinTable = gSineTable;
        sinYaw = sinTable + (yaw & 0xFF);
        rz = (y - (*sinYaw / 0x40) * x) / 0x100;
        pt.z = rz;
        rx = (x * (*cosYaw / 0x40) + (*sinYaw / 0x40) * z) / 0x100;
        pt.x = rx;
        /* tilt by timer */
        t = sy;
        new_var = sinTable;
        cosTilt = &gCosineTable[mask & timer];
        t = t * (*cosTilt / 0x40);
        sinTilt = new_var + (mask & timer);
        y = rz;
        ry = (t - (*sinTilt / 0x40) * y) / 0x100;
        pt.y = ry;
        pt.z = (rz * (*cosTilt / 0x40) + (*sinTilt / 0x40) * sy) / 0x100;
        /* spin in the screen plane by timer / 4, then lift 8 pixels */
        t = rx;
        cosSpin = &gCosineTable[(timer / 4) & 0xFF];
        t = t * (*cosSpin / 0x40);
        sinSpin = new_var + ((timer / 4) & 0xFF);
        t = (t - (*sinSpin / 0x40) * ry) / 0x100;
        pt.x = t;
        pt.y = (ry * (*cosSpin / 0x40) + (*sinSpin / 0x40) * rx) / 0x100 - 0x800;

        if (obj->flags & 0x80)
        {
            x = obj->posX;
            pos = t;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x - pos;
        }
        else
        {
            x = obj->posX;
            pos = t;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, p1, p2, 0);
        oam_place_points(pslot, h, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!saved)
        {
            pt.oam = gModelCtx->oamCur;
            saved = 1;
        }
    }
    if (saved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    timer += 2;
    words = obj->data;
    *words = timer;
}

void obj_grow_spin_points_26d0(struct PointObj *obj)
{
    u32 *words;
    s16 *new_var;
    struct ModelPoint pt;
    struct PartObj *rec;
    s32 timer;
    u32 h;
    u32 saved;
    s32 i;
    s32 yaw;
    s32 *p1;
    s32 *p2;
    struct OamNode **pslot;
    s16 *cosYaw;
    s16 *sinYaw;
    s16 *cosTilt;
    s16 *sinTilt;
    s16 *cosSpin;
    s16 *sinSpin;
    s16 *sinTable;
    s32 x;
    s32 y;
    s32 z;
    s32 sy;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 t;
    s32 pos;
    s32 mask;

    words = obj->data;
    timer = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    h = block_flag_byte(rec);
    saved = 0;
    oam_list_rows_b(pt.oam, h);
    p1 = &pt.y;
    p2 = &pt.z;
    pslot = &pt.oam;
    yaw = timer * 2;
    mask = 0xFF;
    for (i = 0; i < 8; i++)
    {
        x = *words++;
        pt.x = x;
        y = *words++;
        pt.y = y;
        z = *words++;
        pt.z = z;
        t = (yaw + timer) * 0x20 + 0x800;
        x = (x * t) / 0x100;
        pt.x = x;
        sy = (y * t) / 0x100;
        pt.y = sy;
        z = (z * t) / 0x100;
        pt.z = z;
        /* spin about the vertical axis */
        y = z;
        cosYaw = &gCosineTable[yaw & 0xFF];
        y = y * (*cosYaw / 0x40);
        sinTable = gSineTable;
        sinYaw = sinTable + (yaw & 0xFF);
        rz = (y - (*sinYaw / 0x40) * x) / 0x100;
        pt.z = rz;
        rx = (x * (*cosYaw / 0x40) + (*sinYaw / 0x40) * z) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        new_var = sinTable;
        cosTilt = &gCosineTable[mask & timer];
        t = t * (*cosTilt / 0x40);
        sinTilt = new_var + (mask & timer);
        y = rz;
        ry = (t - (*sinTilt / 0x40) * y) / 0x100;
        pt.y = ry;
        pt.z = (rz * (*cosTilt / 0x40) + (*sinTilt / 0x40) * sy) / 0x100;
        /* turn around the z axis */
        t = rx;
        cosSpin = &gCosineTable[(timer / 4) & 0xFF];
        t = t * (*cosSpin / 0x40);
        sinSpin = new_var + ((timer / 4) & 0xFF);
        t = (t - (*sinSpin / 0x40) * ry) / 0x100;
        pt.x = t;
        pt.y = (ry * (*cosSpin / 0x40) + (*sinSpin / 0x40) * rx) / 0x100;

        if (obj->flags & 0x80)
        {
            x = obj->posX;
            pos = t;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x - pos;
        }
        else
        {
            x = obj->posX;
            pos = t;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, p1, p2, 0);
        oam_place_points(pslot, h, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!saved)
        {
            pt.oam = gModelCtx->oamCur;
            saved = 1;
        }
    }
    if (saved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    timer += 2;
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    words = obj->data;
    *words = timer;
}

void obj_grow_spin_points_2980(struct PointObj *obj)
{
    struct ModelPoint pt;
    u32 *words;
    s16 *new_var;
    struct PartObj *rec;
    s32 timer;
    u32 h;
    u32 saved;
    s32 i;
    s32 yaw;
    s32 *p1;
    s32 *p2;
    struct OamNode **pslot;
    s16 *cosYaw;
    s16 *sinYaw;
    s16 *cosTilt;
    s16 *sinTilt;
    s16 *cosSpin;
    s16 *sinSpin;
    s16 *sinTable;
    s32 x;
    s32 y;
    s32 z;
    s32 sy;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 t;
    s32 pos;
    s32 mask;
    words = obj->data;
    timer = *(words++);
    rec = obj->rec;
    pt.oam = rec->model;
    h = block_flag_byte(rec);
    saved = 0;
    oam_list_rows_b(pt.oam, h);
    p1 = &pt.y;
    p2 = &pt.z;
    pslot = &pt.oam;
    yaw = timer * 2;
    mask = 0xFF;
    for (i = 0; i < 8; i++)
    {
        x = *(words++);
        pt.x = x;
        y = *(words++);
        pt.y = y;
        z = *(words++);
        pt.z = z;
        t = ((yaw + timer) * 0x20) + 0x800;
        x = (x * t) / 0x100;
        pt.x = x;
        sy = (y * t) / 0x100;
        pt.y = sy;
        z = (z * t) / 0x100;
        pt.z = z;
        y = z;
        cosYaw = &gCosineTable[yaw & 0xFF];
        y = y * ((*cosYaw) / 0x40);
        sinTable = gSineTable;
        sinYaw = sinTable + (yaw & 0xFF);
        rz = (y - (((*sinYaw) / 0x40) * x)) / 0x100;
        pt.z = rz;
        rx = ((x * ((*cosYaw) / 0x40)) + (((*sinYaw) / 0x40) * z)) / 0x100;
        pt.x = rx;
        t = sy;
        new_var = sinTable;
        cosTilt = &gCosineTable[mask & timer];
        t = t * ((*cosTilt) / 0x40);
        sinTilt = new_var + (mask & timer);
        y = rz;
        ry = (t - (((*sinTilt) / 0x40) * y)) / 0x100;
        pt.y = ry;
        pt.z = ((rz * ((*cosTilt) / 0x40)) + (((*sinTilt) / 0x40) * sy)) / 0x100;
        t = rx;
        cosSpin = &gCosineTable[(timer / 4) & 0xFF];
        t = t * ((*cosSpin) / 0x40);
        sinSpin = new_var + ((timer / 4) & 0xFF);
        t = (t - (((*sinSpin) / 0x40) * ry)) / 0x100;
        pt.x = t;
        pt.y = (((ry * ((*cosSpin) / 0x40)) + (((*sinSpin) / 0x40) * rx)) / 0x100) - 0xC00;
        if (obj->flags & 0x80)
        {
            x = obj->posX;
            pos = t;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x - pos;
        }
        else
        {
            x = obj->posX;
            pos = t;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = x + pos;
        }
        pt.y = obj->posY + (pt.y / 0x100);
        pt.z = obj->posZ + (pt.z / 0x100);
        offset_words_camera(&pt.x, p1, p2, 0);
        oam_place_points(pslot, h, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!saved)
        {
            pt.oam = gModelCtx->oamCur;
            saved = 1;
        }
    }

    if (saved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    timer += 2;
    rec->unkC = (obj->flags & 0x80) ? ((-timer) << 9) : (timer << 9);
    rec->unk4 = 0x1F0;
    rec->unk6 = 0x1F0;
    words = obj->data;
    *words = timer;
}

/*
 * Effect update: two sprites whose offsets (8.8 fixed point) are scaled by a
 * fixed zoom, turned by a yaw angle that swings back and forth like a spring
 * (the angle also lifts them in Y), tilted by a fixed pitch (angle 12), then
 * drawn around the object (mirrored in X when flag 0x80 is set).
 */
void obj_spring_turn_points_2c50(struct PointObj *obj)
{
    s32 x;
    s32 y;
    s32 z;
    struct OamNode *oam;
    s32 *state;
    s32 zoom;
    s32 angle;
    s32 angleVel;
    u32 rowCount;
    u32 oamTaken;
    s32 i;

    state = obj->data;
    zoom = *state++;
    angle = *state++;
    angleVel = *state++;
    oam = obj->rec->model;
    rowCount = block_flag_byte(obj->rec);
    oamTaken = 0;
    oam_list_rows_b(oam, rowCount);
    for (i = 0; i < 2; i++)
    {
        MODEL_READ_POINT(x, y, z, state);
        MODEL_SCALE(x, y, z, zoom);
        MODEL_ROTATE(z, x, angle);
        MODEL_ROTATE(y, z, 12);
        y += angle;
        MODEL_PLACE(x, y, z, obj);
        MODEL_DRAW_POINT(oam, rowCount, oamTaken, x, y, z);
    }
    MODEL_END(oam, oamTaken);
    /* spring: the angle accelerates back towards 0 */
    angle += angleVel;
    angleVel -= angle / 0x80;
    state = obj->data;
    *state++ = zoom;
    *state++ = angle;
    *state = angleVel;
}
