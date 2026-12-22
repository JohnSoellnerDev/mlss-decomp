/* Zoom models that fall, slide or drop, using fixed table angles. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/model_point.h"
#include "struct/point1_obj.h"
#include "system/ram_routines.h"
#include "point1_obj.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "effect/point_model_zoom_fall.h"
#include "globals.h"

/* Draws one frame of the zoom-and-slide model: the object's 8 points (its data holds the zoom, the zoom
   speed and the slide offset, each as 3 words) are scaled by zoom/0x100, turned 90 degrees, placed
   at the object's position and slid by `slide` along x, then drawn. The zoom then grows by its speed,
   which decays to 2/3 each frame, and the slide moves 0x80 back for the next frame. */
void obj_model8_zoom_xslide_a770(struct Point1Obj *obj)
{
    struct ModelPoint l;
    u32 *words;
    s32 zoom;
    s32 zoomVel;
    s32 slide;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *pY;
    s32 *pZ;
    struct OamNode **pModel;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 sy;
    s32 sz;
    s32 ry;
    s32 rz;
    s32 rz2;
    s32 rx;
    s32 pos;
    s32 t;

    words = obj->data;
    zoom = *words++;
    zoomVel = *words++;
    slide = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.oam, blockFlags);
    pY = &l.y;
    pZ = &l.z;
    pModel = &l.oam;
    pointsLeft = 7;
    for (;;)
    {
        srcX = *words++;
        l.x = srcX;
        srcY = *words++;
        l.y = srcY;
        srcZ = *words++;
        l.z = srcZ;
        l.x = (srcX * zoom) / 0x100;
        sy = (srcY * zoom) / 0x100;
        l.y = sy;
        sz = (srcZ * zoom) / 0x100;
        l.z = sz;
        pos = sy;
        pos = pos * (gCosineTable[64] / 0x40);
        ry = (pos - (gSineTable[64] / 0x40) * sz) / 0x100;
        l.y = ry;
        rz = (sz * (gCosineTable[64] / 0x40) + (gSineTable[64] / 0x40) * sy) / 0x100;
        l.z = rz;
        pos = rz;
        rz2 = (pos * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * l.x) / 0x100;
        l.z = rz2;
        pos = l.x;
        rx = (pos * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * rz) / 0x100 + slide;
        l.x = rx;
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            t = rx;
            if (t < 0)
            {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos - t;
        }
        else
        {
            pos = obj->posX;
            t = rx;
            if (t < 0)
            {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos + t;
        }
        pos = obj->posY;
        t = l.y;
        if (t < 0)
        {
            t += 0xFF;
        }
        t >>= 8;
        l.y = pos + t;
        pos = obj->posZ;
        t = l.z;
        if (t < 0)
        {
            t += 0xFF;
        }
        t >>= 8;
        l.z = pos + t;
        offset_words_camera(&l.x, pY, pZ, 0);
        oam_place_points(pModel, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved)
        {
            l.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
        pointsLeft--;
        if (pointsLeft < 0)
        {
            break;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = l.oam;
    }
    zoom += zoomVel;
    zoomVel = (zoomVel * 2) / 3;
    slide -= 0x80;
    words = obj->data;
    *words++ = zoom;
    *words++ = zoomVel;
    *words = slide;
}

/* One-point object that doesn't move: draws its single piece at the 24.8 fixed-point offset in
 * obj->data (3 words) from the object's position, mirrored in x when flags bit 7 is set, and sets
 * the record's size (unk4, unk6) to 0x160. */
void obj_point_static_oam_160_a99c(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *words;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offX;
    s32 tmp;
    s32 ofs;

    words = obj->data;
    rec = obj->rec;
    pt.oam = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        offX = *words++;
        pt.x = offX;
        pt.y = *words++;
        pt.z = *words++;
        /* flags bit 7: mirrored in x */
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            ofs = offX;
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
            ofs = offX;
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
    rec->unk4 = 0x160;
    rec->unk6 = 0x160;
}

/* Zoom object update (same shape as zoom_turn_a534): the 8 points are scaled by the zoom, tilted by
 * table angles 64 and 82, moved by the object's position and placed as OAM points. Then the zoom
 * grows by its velocity, the velocity decays to 7/8 and the x offset steps. */
void obj_model8_zoom_vel7_oam_130_aaa0(struct Point1Obj *obj)
{
    struct ModelPoint l;
    s32 xOff;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *p1;
    s32 *p2;
    struct OamNode **pslot;
    u32 *words;
    s32 zoom;
    s32 vel;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 scaledY;
    s32 scaledZ;
    s32 pitchY;
    s32 pitchZ;
    s32 yawX;
    s32 pos;
    s32 t;

    words = obj->data;
    zoom = *words++;
    vel = *words++;
    xOff = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.oam, blockFlags);
    p1 = &l.y;
    p2 = &l.z;
    pslot = &l.oam;
    pointsLeft = 7;
    for (;;)
    {
        srcX = *words++;
        l.x = srcX;
        srcY = *words++;
        l.y = srcY;
        srcZ = *words++;
        l.z = srcZ;
        l.x = (srcX * zoom) / 0x100;
        scaledY = (srcY * zoom) / 0x100;
        l.y = scaledY;
        scaledZ = (srcZ * zoom) / 0x100;
        l.z = scaledZ;
        pos = scaledY;
        pos = pos * (gCosineTable[64] / 0x40);
        pitchY = (pos - (gSineTable[64] / 0x40) * scaledZ) / 0x100;
        l.y = pitchY;
        pitchZ = (scaledZ * (gCosineTable[64] / 0x40) + (gSineTable[64] / 0x40) * scaledY) / 0x100;
        l.z = pitchZ;
        pos = pitchZ;
        l.z = (pos * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * l.x) / 0x100;
        pos = l.x;
        yawX = (pos * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * pitchZ) / 0x100;
        l.x = yawX;
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            t = yawX;
            if (t < 0)
            {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos - t;
        }
        else
        {
            pos = obj->posX;
            t = yawX;
            if (t < 0)
            {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos + t;
        }
        pos = obj->posY;
        t = l.y;
        if (t < 0)
        {
            t += 0xFF;
        }
        t >>= 8;
        l.y = pos + t;
        pos = obj->posZ;
        t = l.z;
        if (t < 0)
        {
            t += 0xFF;
        }
        t >>= 8;
        l.z = pos + t;
        offset_words_camera(&l.x, p1, p2, 0);
        oam_place_points(pslot, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved)
        {
            l.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
        pointsLeft--;
        if (pointsLeft < 0)
        {
            break;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = l.oam;
    }
    zoom += vel;
    vel = (vel * 7) / 8;
    xOff -= 0x80;
    rec->unk4 = 0x130;
    rec->unk6 = 0x130;
    words = obj->data;
    *words++ = zoom;
    *words++ = vel;
    *words = xOff;
}

/* Zoom object update (same shape as obj_model8_zoom_vel7_oam_130_aaa0): the 8 points are scaled by
 * the zoom, tilted by table angles 64 and 82, moved by the object's position and placed as OAM
 * points. Then the zoom grows by its velocity, the velocity decays to 7/8 and the x offset steps. */
void obj_model8_zoom_vel7_oam_130_acd8(struct Point1Obj *obj)
{
    struct ModelPoint l;
    s32 xOff;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *p1;
    s32 *p2;
    struct OamNode **pslot;
    u32 *words;
    s32 zoom;
    s32 vel;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 scaledY;
    s32 scaledZ;
    s32 pitchY;
    s32 pitchZ;
    s32 yawX;
    s32 pos;
    s32 t;

    words = obj->data;
    zoom = *words++;
    vel = *words++;
    xOff = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.oam, blockFlags);
    p1 = &l.y;
    p2 = &l.z;
    pslot = &l.oam;
    pointsLeft = 7;
    for (;;)
    {
        srcX = *words++;
        l.x = srcX;
        srcY = *words++;
        l.y = srcY;
        srcZ = *words++;
        l.z = srcZ;
        l.x = (srcX * zoom) / 0x100;
        scaledY = (srcY * zoom) / 0x100;
        l.y = scaledY;
        scaledZ = (srcZ * zoom) / 0x100;
        l.z = scaledZ;
        pos = scaledY;
        pos = pos * (gCosineTable[64] / 0x40);
        pitchY = (pos - (gSineTable[64] / 0x40) * scaledZ) / 0x100;
        l.y = pitchY;
        pitchZ = (scaledZ * (gCosineTable[64] / 0x40) + (gSineTable[64] / 0x40) * scaledY) / 0x100;
        l.z = pitchZ;
        pos = pitchZ;
        l.z = (pos * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * l.x) / 0x100;
        pos = l.x;
        yawX = (pos * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * pitchZ) / 0x100;
        l.x = yawX;
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            t = yawX;
            if (t < 0)
            {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos - t;
        }
        else
        {
            pos = obj->posX;
            t = yawX;
            if (t < 0)
            {
                t += 0xFF;
            }
            t >>= 8;
            l.x = pos + t;
        }
        pos = obj->posY;
        t = l.y;
        if (t < 0)
        {
            t += 0xFF;
        }
        t >>= 8;
        l.y = pos + t;
        pos = obj->posZ;
        t = l.z;
        if (t < 0)
        {
            t += 0xFF;
        }
        t >>= 8;
        l.z = pos + t;
        offset_words_camera(&l.x, p1, p2, 0);
        oam_place_points(pslot, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved)
        {
            l.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
        pointsLeft--;
        if (pointsLeft < 0)
        {
            break;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = l.oam;
    }
    zoom += vel;
    vel = (vel * 7) / 8;
    xOff -= 0x80;
    rec->unk4 = 0x130;
    rec->unk6 = 0x130;
    words = obj->data;
    *words++ = zoom;
    *words++ = vel;
    *words = xOff;
}

/*
 * Effect update: draws 5 pieces whose offsets are scaled by the zoom (8.8), tilted by a fixed
 * 12/256 turn around the x axis (y/z plane) and shifted by a common offset. The zoom grows by 4.0
 * every frame while the offset falls with gravity 0x60; state is 4 words in obj->data (zoom,
 * offset x, offset y, offset y speed), then 3 words per piece.
 */
void obj_model5_zoom_drop_af10(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    s32 zoom;
    s32 offsetX;
    s32 offsetY;
    s32 offsetYVel;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 piecesLeft;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offX;
    s32 offY;
    s32 offZ;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 tiltY;
    s32 tiltZ;
    s32 shiftedX;
    s32 tmp;
    s32 ofs;

    state = obj->data;
    zoom = *state++;
    offsetX = *state++;
    offsetY = *state++;
    offsetYVel = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    piecesLeft = 4;
    for (;;)
    {
        offX = *state++;
        pt.x = offX;
        offY = *state++;
        pt.y = offY;
        offZ = *state++;
        pt.z = offZ;

        /* scale the offset by zoom / 256 */
        scaledX = offX * zoom / 0x100;
        pt.x = scaledX;
        scaledY = offY * zoom / 0x100;
        pt.y = scaledY;
        scaledZ = offZ * zoom / 0x100;
        pt.z = scaledZ;

        /* tilt: rotate in the Y/Z plane */
        tmp = scaledY;
        tmp = tmp * (gCosineTable[12] / 0x40);
        tiltY = (tmp - (gSineTable[12] / 0x40) * scaledZ) / 0x100;
        pt.y = tiltY;
        tiltZ = (scaledZ * (gCosineTable[12] / 0x40) + (gSineTable[12] / 0x40) * scaledY) / 0x100;
        pt.z = tiltZ;

        shiftedX = offsetX + scaledX;
        pt.x = shiftedX;
        pt.y = tiltY + offsetY;

        /* flags bit 7: mirrored in x */
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            ofs = shiftedX;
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
            ofs = shiftedX;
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
        piecesLeft--;
        if (piecesLeft < 0)
        {
            break;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    zoom += 0x400;
    offsetY += offsetYVel;
    offsetYVel += 0x60;
    state = obj->data;
    *state++ = zoom;
    *state++ = offsetX;
    *state++ = offsetY;
    *state = offsetYVel;
}

// Five-point object that grows and falls: each point is zoomed (8.8 fixed point), tilted by the
// fixed table angle 12, shifted by the x offset and the fall height and drawn at the object
// (mirrored when flags bit 7 is set). Every frame the zoom grows by 4.0, gravity speeds up the
// fall, and the record's size (0xA0 - shrink) shrinks ever faster.
void obj_model5_zoom_fall_oam_b0e0(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *words;
    s32 zoom;
    s32 shrink;
    s32 shrinkSpeed;
    s32 offsetX;
    s32 fallY;
    s32 fallSpeed;
    struct PartObj *rec;
    u32 oamFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *pY;
    s32 *pZ;
    struct OamNode **pModel;
    s32 px;
    s32 py;
    s32 pz;
    s32 zx;
    s32 zy;
    s32 zz;
    s32 tiltY;
    s32 tiltZ;
    s32 shiftedX;
    s32 t;
    s32 pos;

    // State: six words in obj->data, followed by the points.
    words = obj->data;
    zoom = *words++;
    shrink = *words++;
    shrinkSpeed = *words++;
    offsetX = *words++;
    fallY = *words++;
    fallSpeed = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    oamFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, oamFlags);
    pY = &pt.y;
    pZ = &pt.z;
    pModel = &pt.oam;
    pointsLeft = 4;
    for (;;)
    {
        // The point's offset from the object.
        px = *words++;
        pt.x = px;
        py = *words++;
        pt.y = py;
        pz = *words++;
        pt.z = pz;
        // Zoom it.
        zx = px * zoom / 0x100;
        pt.x = zx;
        zy = py * zoom / 0x100;
        pt.y = zy;
        zz = pz * zoom / 0x100;
        pt.z = zz;
        // Tilt it.
        t = zy;
        t = t * (gCosineTable[12] / 0x40);
        tiltY = (t - (gSineTable[12] / 0x40) * zz) / 0x100;
        pt.y = tiltY;
        tiltZ = (zz * (gCosineTable[12] / 0x40) + (gSineTable[12] / 0x40) * zy) / 0x100;
        pt.z = tiltZ;
        // Shift it and let it fall.
        shiftedX = offsetX + zx;
        pt.x = shiftedX;
        pt.y = tiltY + fallY;
        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = shiftedX;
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
            pos = shiftedX;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        t = obj->posY;
        pos = pt.y;
        if (pos < 0)
        {
            pos += 0xFF;
        }
        pos >>= 8;
        pt.y = t + pos;
        t = obj->posZ;
        pos = pt.z;
        if (pos < 0)
        {
            pos += 0xFF;
        }
        pos >>= 8;
        pt.z = t + pos;
        offset_words_camera(&pt.x, pY, pZ, 0);
        oam_place_points(pModel, oamFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved)
        {
            pt.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
        pointsLeft--;
        if (pointsLeft < 0)
        {
            break;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
    zoom += 0x400;
    fallY += fallSpeed;
    fallSpeed += 0x60; // gravity
    shrink += shrinkSpeed;
    shrinkSpeed += 1;
    rec->unk4 = 0xA0 - shrink;
    rec->unk6 = 0xA0 - shrink;
    words = obj->data;
    *words++ = zoom;
    *words++ = shrink;
    *words++ = shrinkSpeed;
    *words++ = offsetX;
    *words++ = fallY;
    *words = fallSpeed;
}

/* Places the eight points of an 8-point model at the object's position, scaled by
 * the zoom (a 0x100 = 1.0 fixed point), then rotates them by the two fixed angles
 * (cos/sin table index 64 and 96). Afterwards the zoom grows by its velocity and the
 * velocity decays by 9/10; both are kept in the object's data words. */
void obj_model8_zoom_vel9_b2d8(struct Point1Obj *obj)
{
    struct ModelPoint l;
    struct PartObj *rec;
    s32 zoom;
    s32 vel;
    u32 *words;
    u32 flag_byte;
    u32 model_saved;
    s32 i;
    s32 *y_ptr;
    s32 *z_ptr;
    struct OamNode **model_ptr;
    s32 px;
    s32 rot_y;
    s32 rot_z;
    s32 y2;
    s32 x2;
    s32 z2;
    s32 tmp;
    s32 pos;

    words = obj->data;
    zoom = *words++;
    vel = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    flag_byte = block_flag_byte(rec);
    model_saved = 0;
    oam_list_rows_b(l.oam, flag_byte);
    y_ptr = &l.y;
    z_ptr = &l.z;
    model_ptr = &l.oam;
    for (i = 0; i < 8; i++)
    {
        px = *words++;
        l.x = px;
        l.y = *words++;
        l.z = *words++;
        l.x = (px * zoom) / 0x100;
        rot_y = (l.y * zoom) / 0x100;
        l.y = rot_y;
        rot_z = (l.z * zoom) / 0x100;
        l.z = rot_z;
        tmp = rot_y;
        tmp = tmp * (gCosineTable[64] / 0x40);
        y2 = (tmp - (gSineTable[64] / 0x40) * rot_z) / 0x100;
        l.y = y2;
        z2 = (rot_z * (gCosineTable[64] / 0x40) + ((gSineTable[64] / 0x40) * rot_y)) / 0x100;
        l.z = z2;
        tmp = z2;
        l.z = (tmp * (gCosineTable[96] / 0x40) - (gSineTable[96] / 0x40) * l.x) / 0x100;
        tmp = l.x;
        x2 = ((tmp * (gCosineTable[96] / 0x40)) + (gSineTable[96] / 0x40) * z2) / 0x100;
        l.x = x2;

        /* Flag 0x80 mirrors the object horizontally. */
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            pos = x2;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            l.x = tmp - pos;
        }
        else
        {
            tmp = obj->posX;
            pos = x2;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            l.x = tmp + pos;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera(&l.x, y_ptr, z_ptr, 0);
        oam_place_points(model_ptr, flag_byte, l.x, l.y, l.z << 14, 0, 0);
        if (!model_saved)
        {
            l.oam = gModelCtx->oamCur;
            model_saved = 1;
        }
    }
    if (model_saved)
    {
        gModelCtx->oamCur = l.oam;
    }
    zoom += vel;
    vel = (vel * 9) / 10;
    words = obj->data;
    *words++ = zoom;
    *words = vel;
}

/* Places the eight points of an 8-point model at the object's position, scaled by
 * the zoom (a 0x100 = 1.0 fixed point), then rotates them by the two fixed angles
 * (cos/sin table index 64 and 96). Afterwards the zoom grows by its velocity and the
 * velocity decays by 9/10; both are kept in the object's data words. */
void obj_model8_zoom_vel9_b4f0(struct Point1Obj *obj)
{
    struct ModelPoint l;
    struct PartObj *rec;
    s32 zoom;
    s32 vel;
    u32 *words;
    u32 flag_byte;
    u32 model_saved;
    s32 i;
    s32 *y_ptr;
    s32 *z_ptr;
    struct OamNode **model_ptr;
    s32 px;
    s32 rot_y;
    s32 rot_z;
    s32 y2;
    s32 x2;
    s32 z2;
    s32 tmp;
    s32 pos;

    words = obj->data;
    zoom = *words++;
    vel = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    flag_byte = block_flag_byte(rec);
    model_saved = 0;
    oam_list_rows_b(l.oam, flag_byte);
    y_ptr = &l.y;
    z_ptr = &l.z;
    model_ptr = &l.oam;
    for (i = 0; i < 8; i++)
    {
        px = *words++;
        l.x = px;
        l.y = *words++;
        l.z = *words++;
        l.x = (px * zoom) / 0x100;
        rot_y = (l.y * zoom) / 0x100;
        l.y = rot_y;
        rot_z = (l.z * zoom) / 0x100;
        l.z = rot_z;
        tmp = rot_y;
        tmp = tmp * (gCosineTable[64] / 0x40);
        y2 = (tmp - (gSineTable[64] / 0x40) * rot_z) / 0x100;
        l.y = y2;
        z2 = (rot_z * (gCosineTable[64] / 0x40) + ((gSineTable[64] / 0x40) * rot_y)) / 0x100;
        l.z = z2;
        tmp = z2;
        l.z = (tmp * (gCosineTable[96] / 0x40) - (gSineTable[96] / 0x40) * l.x) / 0x100;
        tmp = l.x;
        x2 = ((tmp * (gCosineTable[96] / 0x40)) + (gSineTable[96] / 0x40) * z2) / 0x100;
        l.x = x2;

        /* Flag 0x80 mirrors the object horizontally. */
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            pos = x2;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            l.x = tmp - pos;
        }
        else
        {
            tmp = obj->posX;
            pos = x2;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            l.x = tmp + pos;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera(&l.x, y_ptr, z_ptr, 0);
        oam_place_points(model_ptr, flag_byte, l.x, l.y, l.z << 14, 0, 0);
        if (!model_saved)
        {
            l.oam = gModelCtx->oamCur;
            model_saved = 1;
        }
    }
    if (model_saved)
    {
        gModelCtx->oamCur = l.oam;
    }
    zoom += vel;
    vel = (vel * 9) / 10;
    words = obj->data;
    *words++ = zoom;
    *words = vel;
}

/* Places the eight points of an 8-point model at the object's position, scaled by
 * the zoom (a 0x100 = 1.0 fixed point), then rotates them by the two fixed angles
 * (cos/sin table index 64 and 96). Afterwards the zoom grows by its velocity and the
 * velocity decays by 9/10; both are kept in the object's data words. */
void obj_model8_zoom_vel9_b708(struct Point1Obj *obj)
{
    struct ModelPoint l;
    struct PartObj *rec;
    s32 zoom;
    s32 vel;
    u32 *words;
    u32 flag_byte;
    u32 model_saved;
    s32 i;
    s32 *y_ptr;
    s32 *z_ptr;
    struct OamNode **model_ptr;
    s32 px;
    s32 rot_y;
    s32 rot_z;
    s32 y2;
    s32 x2;
    s32 z2;
    s32 tmp;
    s32 pos;

    words = obj->data;
    zoom = *words++;
    vel = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    flag_byte = block_flag_byte(rec);
    model_saved = 0;
    oam_list_rows_b(l.oam, flag_byte);
    y_ptr = &l.y;
    z_ptr = &l.z;
    model_ptr = &l.oam;
    for (i = 0; i < 8; i++)
    {
        px = *words++;
        l.x = px;
        l.y = *words++;
        l.z = *words++;
        l.x = (px * zoom) / 0x100;
        rot_y = (l.y * zoom) / 0x100;
        l.y = rot_y;
        rot_z = (l.z * zoom) / 0x100;
        l.z = rot_z;
        tmp = rot_y;
        tmp = tmp * (gCosineTable[64] / 0x40);
        y2 = (tmp - (gSineTable[64] / 0x40) * rot_z) / 0x100;
        l.y = y2;
        z2 = (rot_z * (gCosineTable[64] / 0x40) + ((gSineTable[64] / 0x40) * rot_y)) / 0x100;
        l.z = z2;
        tmp = z2;
        l.z = (tmp * (gCosineTable[96] / 0x40) - (gSineTable[96] / 0x40) * l.x) / 0x100;
        tmp = l.x;
        x2 = ((tmp * (gCosineTable[96] / 0x40)) + (gSineTable[96] / 0x40) * z2) / 0x100;
        l.x = x2;

        /* Flag 0x80 mirrors the object horizontally. */
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            pos = x2;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            l.x = tmp - pos;
        }
        else
        {
            tmp = obj->posX;
            pos = x2;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            l.x = tmp + pos;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera(&l.x, y_ptr, z_ptr, 0);
        oam_place_points(model_ptr, flag_byte, l.x, l.y, l.z << 14, 0, 0);
        if (!model_saved)
        {
            l.oam = gModelCtx->oamCur;
            model_saved = 1;
        }
    }
    if (model_saved)
    {
        gModelCtx->oamCur = l.oam;
    }
    zoom += vel;
    vel = (vel * 9) / 10;
    words = obj->data;
    *words++ = zoom;
    *words = vel;
}

/*
 * Effect update: draws 2 pieces whose offsets are scaled by the zoom (8.8) and tilted by a fixed
 * 12/256 turn around the x axis (y/z plane). The zoom grows by its speed every frame and the speed
 * drops to 4/5; state is 2 words in obj->data (zoom, zoom speed), then 3 words per piece.
 */
void obj_tilt_zoom2_b920(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    struct PartObj *rec;
    s32 zoom;
    s32 zoomVel;
    u32 *state;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 tiltY;
    s32 tmp;
    s32 ofs;

    state = obj->data;
    zoom = *state++;
    zoomVel = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 2; i++)
    {
        offX = *state++;
        pt.x = offX;
        pt.y = *state++;
        pt.z = *state++;

        /* scale the offset by zoom / 256 */
        scaledX = (offX * zoom) / 0x100;
        pt.x = scaledX;
        scaledY = (pt.y * zoom) / 0x100;
        pt.y = scaledY;
        scaledZ = (pt.z * zoom) / 0x100;
        pt.z = scaledZ;

        /* tilt: rotate in the Y/Z plane */
        tmp = scaledY;
        tmp = tmp * (gCosineTable[12] / 0x40);
        tiltY = (tmp - (gSineTable[12] / 0x40) * scaledZ) / 0x100;
        pt.y = tiltY;
        pt.z = ((scaledZ * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * scaledY)) / 0x100;

        /* flags bit 7: mirrored in x */
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            ofs = scaledX;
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
            ofs = scaledX;
            if (ofs < 0)
            {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = tmp + ofs;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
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
    zoom += zoomVel;
    zoomVel = (zoomVel * 4) / 5;
    state = obj->data;
    *state++ = zoom;
    *state = zoomVel;
}
