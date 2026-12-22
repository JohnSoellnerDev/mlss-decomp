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
#include "effect/point_model_bounce_turn.h"
#include "globals.h"

// Four-point object that bounces like a ball: each point is zoomed (8.8 fixed point), turned by the
// fixed table angles 40 (around the vertical axis) and 16 (tilt), lifted by the bounce height and
// drawn at the object (mirrored when flags bit 7 is set). Every frame gravity pulls the bounce
// down; each landing halves the zoom speed, weakens the rebound and slows the spin, whose angle
// goes into rec->unkC.
void zoom_bounce_94fc(struct Point1Obj *obj)
{
    s16 *cosTab;
    s16 *sinTab;
    s16 *cosYaw;
    s16 *sinYaw;
    struct ModelPoint pt;
    s32 zoom;
    s32 zoomVel;
    s32 bounceY;
    s32 bounceVel;
    s32 rebound;
    s32 spin;
    s32 spinSpeed;
    struct PartObj *rec;
    u32 *words;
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
    s32 yawX;
    s32 tiltY;
    s32 yawZ;
    s32 tiltZ;
    s32 t;
    s32 pos;

    words = obj->data;
    zoom = *words++;
    zoomVel = *words++;
    bounceY = *words++;
    bounceVel = *words++;
    rebound = *words++;
    spin = *words++;
    spinSpeed = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    oamFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, oamFlags);
    pY = &pt.y;
    pZ = &pt.z;
    pModel = &pt.oam;
    pointsLeft = 3;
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
        zx = (px * zoom) / 0x100;
        pt.x = zx;
        zy = (py * zoom) / 0x100;
        pt.y = zy;
        zz = (pz * zoom) / 0x100;
        pt.z = zz;
        // Turn it around the vertical axis...
        t = zz;
        cosTab = gCosineTable;
        cosYaw = cosTab + 40;
        t = t * (*cosYaw / 0x40);
        sinTab = gSineTable;
        sinYaw = &gSineTable[40];
        yawZ = (t - (*sinYaw / 0x40) * zx) / 0x100;
        pt.z = yawZ;
        yawX = (zx * (*cosYaw / 0x40) + (*sinYaw / 0x40) * zz) / 0x100;
        pt.x = yawX;
        // ...and tilt it.
        t = zy;
        t = t * (cosTab[16] / 0x40);
        tiltY = (t - (sinTab[16] / 0x40) * yawZ) / 0x100;
        pt.y = tiltY;
        tiltZ = ((yawZ * (cosTab[16] / 0x40)) + (sinTab[16] / 0x40) * zy) / 0x100;
        pt.z = tiltZ;
        pt.y = tiltY + bounceY;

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
    s16 *cosTab;
    s16 *sinTab;
    s16 *cosYaw;
    s16 *sinYaw;
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 bounceY;
    s32 bounceVel;
    s32 rebound;
    s32 spin;
    s32 spinSpeed;
    struct PartObj *rec;
    u32 *words;
    u32 oamFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *ptY;
    s32 *ptZ;
    struct OamNode **ptModel;
    s32 modelX;
    s32 modelY;
    s32 modelZ;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 yawX;
    s32 pitchY;
    s32 yawZ;
    s32 pitchZ;
    s32 t;
    s32 pos;

    words = obj->data;
    scale = *words++;
    scaleSpeed = *words++;
    bounceY = *words++;
    bounceVel = *words++;
    rebound = *words++;
    spin = *words++;
    spinSpeed = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    oamFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, oamFlags);
    ptY = &pt.y;
    ptZ = &pt.z;
    ptModel = &pt.oam;
    pointsLeft = 3;
    for (;;)
    {
        modelX = *words++;
        pt.x = modelX;
        modelY = *words++;
        pt.y = modelY;
        modelZ = *words++;
        pt.z = modelZ;
        scaledX = (modelX * scale) / 0x100;
        pt.x = scaledX;
        scaledY = (modelY * scale) / 0x100;
        pt.y = scaledY;
        scaledZ = (modelZ * scale) / 0x100;
        pt.z = scaledZ;
        t = scaledZ;
        cosTab = gCosineTable;
        cosYaw = cosTab + 40;
        t = t * (*cosYaw / 0x40);
        sinTab = gSineTable;
        sinYaw = &gSineTable[40];
        yawZ = (t - (*sinYaw / 0x40) * scaledX) / 0x100;
        pt.z = yawZ;
        yawX = (scaledX * (*cosYaw / 0x40) + (*sinYaw / 0x40) * scaledZ) / 0x100;
        pt.x = yawX;
        t = scaledY;
        t = t * (cosTab[16] / 0x40);
        pitchY = (t - (sinTab[16] / 0x40) * yawZ) / 0x100;
        pt.y = pitchY;
        pitchZ = ((yawZ * (cosTab[16] / 0x40)) + (sinTab[16] / 0x40) * scaledY) / 0x100;
        pt.z = pitchZ;
        pt.y = pitchY + bounceY;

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
        offset_words_camera(&pt.x, ptY, ptZ, 0);
        oam_place_points(ptModel, oamFlags, pt.x, pt.y, pt.z << 14, 0, 0);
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
    struct ModelPoint pt;
    s16 *cosEntry;
    s16 *sinEntry;
    struct PartObj *rec;
    u32 *data;
    s32 height;
    s32 angle;
    u32 rowCount;
    u32 cursorSaved;
    s32 remaining;
    s32 *zPtr;
    struct OamNode **oamPtr;
    s32 *yPtr;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rotX;
    s32 rotY;
    s32 rotZ;
    s32 tmp;
    s32 screenDX;

    data = obj->data;
    height = *data++;
    angle = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    rowCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, rowCount);
    yPtr = &pt.y;
    zPtr = &pt.z;
    oamPtr = &pt.oam;
    remaining = 3;
    for (;;)
    {
        srcX = *data++;
        pt.x = srcX;
        srcY = *data++;
        pt.y = srcY;
        srcZ = *data++;
        pt.z = srcZ;
        scaledX = (srcX * 3) << 3;
        pt.x = scaledX;
        scaledY = (srcY * 3) << 3;
        pt.y = scaledY;
        scaledZ = (srcZ * 3) << 3;
        pt.z = scaledZ;
        rotY = scaledZ;
        cosEntry = &gCosineTable[angle & 0xFF];
        rotY = rotY * (*cosEntry / 0x40);
        sinEntry = &gSineTable[angle & 0xFF];
        rotZ = (rotY - (*sinEntry / 0x40) * scaledX) / 0x100;
        pt.z = rotZ;
        rotX = (scaledX * (*cosEntry / 0x40) + (*sinEntry / 0x40) * scaledZ) / 0x100;
        pt.x = rotX;
        tmp = scaledY;
        tmp = tmp * (gCosineTable[12] / 0x40);
        rotY = (tmp - (gSineTable[12] / 0x40) * rotZ) / 0x100;
        pt.y = rotY;
        pt.z = ((rotZ * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * scaledY)) / 0x100;
        pt.y = rotY + height;
        tmp = obj->posX;
        screenDX = rotX;
        if (screenDX < 0)
        {
            screenDX += 0xFF;
        }
        screenDX >>= 8;
        pt.x = tmp + screenDX;
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, yPtr, zPtr, 0);
        oam_place_points(oamPtr, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved)
        {
            pt.oam = gModelCtx->oamCur;
            cursorSaved = 1;
        }
        remaining--;
        if (remaining < 0)
        {
            break;
        }
    }
    if (cursorSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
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
    struct ModelPoint pt;
    s16 *cosEntry;
    s16 *sinEntry;
    struct PartObj *rec;
    u32 *words;
    s32 height;
    s32 angle;
    u32 pieceCount;
    u32 cursorSaved;
    s32 remaining;
    s32 *pz;
    struct OamNode **cursor;
    s32 *py;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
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
    remaining = 3;
    for (;;)
    {
        srcX = *words++;
        pt.x = srcX;
        srcY = *words++;
        pt.y = srcY;
        srcZ = *words++;
        pt.z = srcZ;
        scaledX = (srcX * 3) << 3;
        pt.x = scaledX;
        scaledY = (srcY * 3) << 3;
        pt.y = scaledY;
        scaledZ = (srcZ * 3) << 3;
        pt.z = scaledZ;
        ry = scaledZ;
        cosEntry = &gCosineTable[angle & 0xFF];
        ry = ry * (*cosEntry / 0x40);
        sinEntry = &gSineTable[angle & 0xFF];
        rz = (ry - (*sinEntry / 0x40) * scaledX) / 0x100;
        pt.z = rz;
        rx = (scaledX * (*cosEntry / 0x40) + (*sinEntry / 0x40) * scaledZ) / 0x100;
        pt.x = rx;
        tmp = scaledY;
        tmp = tmp * (gCosineTable[12] / 0x40);
        ry = (tmp - (gSineTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * scaledY)) / 0x100;
        pt.y = ry + height;
        tmp = obj->posX;
        dx = rx;
        if (dx < 0)
        {
            dx += 0xFF;
        }
        dx >>= 8;
        pt.x = tmp + dx;
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved)
        {
            pt.oam = gModelCtx->oamCur;
            cursorSaved = 1;
        }
        remaining--;
        if (remaining < 0)
        {
            break;
        }
    }
    if (cursorSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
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
    struct ModelPoint pt;
    s16 *cosEntry;
    s16 *sinEntry;
    struct PartObj *rec;
    u32 *words;
    s32 offX;
    s32 offY;
    s32 angle;
    u32 pieceCount;
    u32 cursorSaved;
    s32 left;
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
    offX = *words++;
    offY = *words++;
    angle = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    left = 3;
    for (;;)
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
        pt.x = rx + offX;
        pt.y = ry + offY;
        tmp = obj->posX;
        dx = pt.x;
        if (dx < 0)
        {
            dx += 0xFF;
        }
        dx >>= 8;
        pt.x = tmp + dx;
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved)
        {
            pt.oam = gModelCtx->oamCur;
            cursorSaved = 1;
        }
        left--;
        if (left < 0)
        {
            break;
        }
    }
    if (cursorSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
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
    struct ModelPoint pt;
    s16 *cosEntry;
    s16 *sinEntry;
    struct PartObj *rec;
    u32 *words;
    s32 offX;
    s32 offY;
    s32 angle;
    u32 pieceCount;
    u32 cursorSaved;
    s32 left;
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
    offX = *words++;
    offY = *words++;
    angle = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    left = 3;
    for (;;)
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
        pt.x = rx + offX;
        pt.y = ry + offY;
        tmp = obj->posX;
        dx = pt.x;
        if (dx < 0)
        {
            dx += 0xFF;
        }
        dx >>= 8;
        pt.x = tmp + dx;
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved)
        {
            pt.oam = gModelCtx->oamCur;
            cursorSaved = 1;
        }
        left--;
        if (left < 0)
        {
            break;
        }
    }
    if (cursorSaved)
    {
        gModelCtx->oamCur = pt.oam;
    }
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
    struct ModelPoint pt;
    u32 *words;
    s32 zoom;
    s32 zoomStep;
    s32 xOff;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *pY;
    s32 *pZ;
    struct OamNode **pModel;
    s32 inX;
    s32 inY;
    s32 inZ;
    s32 scaledY;
    s32 scaledZ;
    s32 turnY;
    s32 turnZ;
    s32 tiltZ;
    s32 tiltX;
    s32 acc;
    s32 pix;

    words = obj->data;
    zoom = *words++;
    zoomStep = *words++;
    xOff = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, blockFlags);
    pY = &pt.y;
    pZ = &pt.z;
    pModel = &pt.oam;
    pointsLeft = 7;
    for (;;)
    {
        inX = *words++;
        pt.x = inX;
        inY = *words++;
        pt.y = inY;
        inZ = *words++;
        pt.z = inZ;
        pt.x = (inX * zoom) / 0x100;
        scaledY = (inY * zoom) / 0x100;
        pt.y = scaledY;
        scaledZ = (inZ * zoom) / 0x100;
        pt.z = scaledZ;
        acc = scaledY;
        acc = acc * (gCosineTable[64] / 0x40);
        turnY = (acc - (gSineTable[64] / 0x40) * scaledZ) / 0x100;
        pt.y = turnY;
        turnZ = (scaledZ * (gCosineTable[64] / 0x40) + (gSineTable[64] / 0x40) * scaledY) / 0x100;
        pt.z = turnZ;
        acc = turnZ;
        tiltZ = (acc * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * pt.x) / 0x100;
        pt.z = tiltZ;
        acc = pt.x;
        tiltX = (acc * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * turnZ) / 0x100 + xOff;
        pt.x = tiltX;
        if (obj->flags & 0x80)
        {
            acc = obj->posX;
            pix = tiltX;
            if (pix < 0)
            {
                pix += 0xFF;
            }
            pix >>= 8;
            pt.x = acc - pix;
        }
        else
        {
            acc = obj->posX;
            pix = tiltX;
            if (pix < 0)
            {
                pix += 0xFF;
            }
            pix >>= 8;
            pt.x = acc + pix;
        }
        acc = obj->posY;
        pix = pt.y;
        if (pix < 0)
        {
            pix += 0xFF;
        }
        pix >>= 8;
        pt.y = acc + pix;
        acc = obj->posZ;
        pix = pt.z;
        if (pix < 0)
        {
            pix += 0xFF;
        }
        pix >>= 8;
        pt.z = acc + pix;
        offset_words_camera(&pt.x, pY, pZ, 0);
        oam_place_points(pModel, blockFlags, pt.x, pt.y, pt.z << 14, 0, 0);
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
    struct ModelPoint l;
    u32 *words;
    s32 zoom;
    s32 vel;
    s32 xOff;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 pointsLeft;
    s32 *p1;
    s32 *p2;
    struct OamNode **pslot;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
    s32 scaledY;
    s32 scaledZ;
    s32 pitchY;
    s32 pitchZ;
    s32 yawZ;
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
        yawZ = (pos * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * l.x) / 0x100;
        l.z = yawZ;
        pos = l.x;
        yawX = (pos * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * pitchZ) / 0x100 + xOff;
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
    vel = (vel * 2) / 3;
    xOff -= 0x80;
    rec->unk4 = 0x140;
    rec->unk6 = 0x140;
    words = obj->data;
    *words++ = zoom;
    *words++ = vel;
    *words = xOff;
}
