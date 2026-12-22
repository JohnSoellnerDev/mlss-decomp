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
    struct ModelPoint pt;
    s16 *cosYaw;
    s16 *sinYaw;
    s16 *cosTilt;
    s16 *sinTilt;
    struct PartObj *rec;
    s32 zoom;
    s32 zoomVel;
    s32 yaw;
    s32 fallY;
    s32 fallVel;
    u32 *words;
    u32 oamFlags;
    u32 modelSaved;
    s32 i;
    s32 *pY;
    s32 *pZ;
    struct OamNode **pModel;
    s32 px;
    s32 zx;
    s32 zy;
    s32 zz;
    s32 yawZ;
    s32 yawX;
    s32 tiltY;
    s32 tiltZ;
    s32 t;
    s32 pos;

    words = obj->data;
    zoom = *words++;
    zoomVel = *words++;
    yaw = *words++;
    fallY = *words++;
    fallVel = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    oamFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, oamFlags);
    pY = &pt.y;
    pZ = &pt.z;
    pModel = &pt.oam;
    for (i = 0; i < 8; i++)
    {
        // The point's offset from the object, zoomed.
        px = *words++;
        pt.x = px;
        pt.y = *words++;
        pt.z = *words++;
        zx = (px * zoom) / 0x100;
        pt.x = zx;
        zy = (pt.y * zoom) / 0x100;
        pt.y = zy;
        zz = (pt.z * zoom) / 0x100;
        pt.z = zz;
        // Turn it around the vertical axis...
        tiltY = zz;
        cosYaw = &gCosineTable[yaw & 0xFF];
        tiltY = tiltY * (*cosYaw / 0x40);
        sinYaw = &gSineTable[yaw & 0xFF];
        yawZ = (tiltY - (*sinYaw / 0x40) * zx) / 0x100;
        pt.z = yawZ;
        yawX = ((zx * (*cosYaw / 0x40)) + ((*sinYaw / 0x40) * zz)) / 0x100;
        pt.x = yawX;
        // ...and tilt it.
        t = zy;
        cosTilt = &gCosineTable[12];
        t = t * (*cosTilt / 0x40);
        sinTilt = &gSineTable[12];
        tiltY = (t - (*sinTilt / 0x40) * yawZ) / 0x100;
        pt.y = tiltY;
        tiltZ = ((yawZ * (*cosTilt / 0x40)) + ((*sinTilt / 0x40) * zy)) / 0x100;
        pt.z = tiltZ;
        pt.y = tiltY + fallY;

        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = yawX;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t - pos;
        }
        else
        {
            t = obj->posX;
            pos = yawX;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, pY, pZ, 0);
        oam_place_points(pModel, oamFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved)
        {
            pt.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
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
    struct ModelPoint pt;
    s16 *cosEntry;
    s16 *sinEntry;
    struct PartObj *rec;
    s32 *words;
    s32 height;
    s32 angle;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 tmp;
    s32 dx;

    words = obj->data;
    height = *words++;
    angle = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 2; i++)
    {
        srcX = *words++;
        pt.x = srcX;
        srcY = *words++;
        pt.y = srcY;
        srcZ = *words++;
        pt.z = srcZ;
        sx = (srcX * 3) << 3;
        pt.x = sx;
        sy = (srcY * 3) << 3;
        pt.y = sy;
        sz = (srcZ * 3) << 3;
        pt.z = sz;
        ry = sz;
        cosEntry = &gCosineTable[angle & 0xFF];
        ry = ry * (*cosEntry / 0x40);
        sinEntry = &gSineTable[angle & 0xFF];
        rz = (ry - (*sinEntry / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosEntry / 0x40) + (*sinEntry / 0x40) * sz) / 0x100;
        pt.x = rx;
        tmp = sy;
        tmp = tmp * (gCosineTable[12] / 0x40);
        ry = (tmp - (gSineTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * sy)) / 0x100;
        pt.y = ry + height;
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            dx = rx;
            if (dx < 0)
            {
                dx += 0xFF;
            }
            dx >>= 8;
            pt.x = tmp - dx;
        }
        else
        {
            tmp = obj->posX;
            dx = rx;
            if (dx < 0)
            {
                dx += 0xFF;
            }
            dx >>= 8;
            pt.x = tmp + dx;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved)
        {
            pt.oam = gModelCtx->oamCur;
            cursorSaved = 1;
        }
    }
    if (cursorSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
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
    struct ModelPoint pt;
    s32 *state;
    s32 zoom;
    s32 angle;
    s32 angleVel;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s16 *cosA;
    s16 *sinA;
    s32 offX;
    s32 offY;
    s32 offZ;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 yawX;
    s32 tmpY;
    s32 yawZ;
    s32 tmp;
    s32 ofs;

    state = obj->data;
    zoom = *state++;
    angle = *state++;
    angleVel = *state++;
    pt.oam = obj->rec->model;
    rowCount = block_flag_byte(obj->rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 2; i++)
    {
        offX = *state++;
        pt.x = offX;
        offY = *state++;
        pt.y = offY;
        offZ = *state++;
        pt.z = offZ;

        /* scale the offset by zoom / 256 */
        scaledX = (offX * zoom) / 0x100;
        pt.x = scaledX;
        scaledY = (offY * zoom) / 0x100;
        pt.y = scaledY;
        scaledZ = (offZ * zoom) / 0x100;
        pt.z = scaledZ;

        /* yaw by the swinging angle: rotate in the X/Z plane */
        tmpY = scaledZ;
        cosA = &gCosineTable[angle & 0xFF];
        tmpY = tmpY * (*cosA / 0x40);
        sinA = &gSineTable[angle & 0xFF];
        yawZ = (tmpY - (*sinA / 0x40) * scaledX) / 0x100;
        pt.z = yawZ;
        yawX = (scaledX * (*cosA / 0x40) + (*sinA / 0x40) * scaledZ) / 0x100;
        pt.x = yawX;

        /* fixed pitch: rotate in the Y/Z plane */
        tmp = scaledY;
        tmp = tmp * (gCosineTable[12] / 0x40);
        tmpY = (tmp - (gSineTable[12] / 0x40) * yawZ) / 0x100;
        pt.y = tmpY;
        pt.z = ((yawZ * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * scaledY)) / 0x100;
        pt.y = tmpY + angle;

        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            ofs = yawX;
            if (ofs < 0)
            {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = tmp - ofs;
        }
        else
        {
            tmp = obj->posX;
            ofs = yawX;
            if (ofs < 0)
            {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = tmp + ofs;
        }
        tmp = obj->posY;
        ofs = pt.y;
        if (ofs < 0)
        {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = tmp + ofs;
        tmp = obj->posZ;
        ofs = pt.z;
        if (ofs < 0)
        {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = tmp + ofs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved)
        {
            pt.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    /* spring: the angle accelerates back towards 0 */
    angle += angleVel;
    angleVel -= angle / 0x80;
    state = obj->data;
    *state++ = zoom;
    *state++ = angle;
    *state = angleVel;
}
