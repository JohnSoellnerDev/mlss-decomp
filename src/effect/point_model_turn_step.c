/* Spinning four-piece models and stepped-zoom single points. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/model_point.h"
#include "struct/point1_obj.h"
#include "point1_obj.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "effect/point_model_turn_step.h"
#include "globals.h"

/*
 * Effect update: four sprites whose offsets (8.8 fixed point) are scaled by a
 * fixed zoom, rotated by a yaw that turns 3 steps per frame and a fixed pitch
 * (angle 64), then drawn around the object (mirrored in X when flag 0x80 is
 * set). The stored zoom velocity is kept but not applied.
 */
void obj_spin_model4_minus3(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 zoom;
    s32 zoomVel;
    s32 yaw;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *state;
    struct PartObj *rec;
    s16 *cosineTable;
    s16 *sineTable;
    s16 *cosYaw;
    s16 *sinYaw;
    s32 offX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 yawX;
    s32 yawZ;
    s32 tmp;
    s32 ofs;

    state = obj->data;
    zoom = *state++;
    zoomVel = *state++;
    yaw = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 4; i++)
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

        /* yaw: rotate in the X/Z plane */
        yawZ = scaledZ;
        cosineTable = gCosineTable;
        cosYaw = cosineTable + (yaw & 0xFF);
        yawZ = yawZ * (*cosYaw / 0x40);
        sineTable = gSineTable;
        sinYaw = sineTable + (yaw & 0xFF);
        yawZ = (yawZ - (*sinYaw / 0x40) * scaledX) / 0x100;
        pt.z = yawZ;
        yawX = (scaledX * (*cosYaw / 0x40) + (*sinYaw / 0x40) * scaledZ) / 0x100;
        pt.x = yawX;

        /* pitch: rotate in the Y/Z plane */
        tmp = scaledY;
        tmp = tmp * (cosineTable[64] / 0x40);
        pt.y = (tmp - (sineTable[64] / 0x40) * yawZ) / 0x100;
        pt.z = ((yawZ * (cosineTable[64] / 0x40)) + ((sineTable[64] / 0x40) * scaledY)) / 0x100;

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
    yaw -= 3;
    state = obj->data;
    *state++ = zoom;
    *state++ = zoomVel;
    *state = yaw;
}

/* Effect update: draws 4 pieces at a fixed scale that spin around the vertical axis (3/256 a frame)
   and are tipped over a quarter turn (64/256) around the x axis; state is 3 words in obj->data
   (scale, scale speed (kept, unused here), spin). */
void obj_spin_model4_plus3(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *state;
    struct PartObj *rec;
    s16 *cosTable;
    s16 *sinTable;
    s16 *cosp;
    s16 *sinp;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 rz;
    s32 t;
    s32 pos;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    spin = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 4; piece++)
    {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* spin around the vertical axis */
        rz = sz;
        cosTable = gCosineTable;
        cosp = cosTable + (spin & 0xFF);
        rz = rz * (*cosp / 0x40);
        sinTable = gSineTable;
        sinp = sinTable + (spin & 0xFF);
        rz = (rz - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tip over a quarter turn around the x axis */
        t = sy;
        t = t * (cosTable[64] / 0x40);
        pt.y = (t - (sinTable[64] / 0x40) * rz) / 0x100;
        pt.z = ((rz * (cosTable[64] / 0x40)) + ((sinTable[64] / 0x40) * sy)) / 0x100;

        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = rx;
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
            pos = rx;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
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
    spin += 3;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state = spin;
}

/* Effect update (same as obj_point1_rem_step31_1618): draws one sprite at its offset (8.8
   fixed point) from the object (mirrored in X when flag 0x80 is set) while it shrinks: the
   sprite scale drops by a speed that slows to 31/32 each frame; state is 2 words in obj->data
   (sprite scale, shrink speed) followed by the sprite's offset (x, y, z). */
void obj_point1_zoom_step31(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 srcX;
    s32 pos;
    s32 t;
    s32 spriteScale;
    s32 shrinkSpeed;

    state = obj->data;
    spriteScale = *state++;
    shrinkSpeed = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (piece = 0; piece < 1; piece++)
    {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            t = srcX;
            if (t < 0)
            {
                t += 0xFF;
            }
            t >>= 8;
            pt.x = pos - t;
        }
        else
        {
            pos = obj->posX;
            t = srcX;
            if (t < 0)
            {
                t += 0xFF;
            }
            t >>= 8;
            pt.x = pos + t;
        }
        pos = obj->posY;
        t = pt.y;
        if (t < 0)
        {
            t += 0xFF;
        }
        t >>= 8;
        pt.y = pos + t;
        pos = obj->posZ;
        t = pt.z;
        if (t < 0)
        {
            t += 0xFF;
        }
        t >>= 8;
        pt.z = pos + t;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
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
    spriteScale -= shrinkSpeed;
    shrinkSpeed = (shrinkSpeed * 31) / 32;
    rec->unk4 = spriteScale;
    rec->unk6 = spriteScale;
    state = obj->data;
    *state++ = spriteScale;
    *state = shrinkSpeed;
}

/* Effect update (like obj_point1_zoom_step31, but slowing to 15/16): draws one sprite at its
   offset (8.8 fixed point) from the object (mirrored in X when flag 0x80 is set) while it
   shrinks: the sprite scale drops by a speed that slows to 15/16 each frame; state is 2 words
   in obj->data (sprite scale, shrink speed) followed by the sprite's offset (x, y, z). */
void obj_point1_zoom_step15(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 srcX;
    s32 pos;
    s32 t;
    s32 spriteScale;
    s32 shrinkSpeed;

    state = obj->data;
    spriteScale = *state++;
    shrinkSpeed = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (piece = 0; piece < 1; piece++)
    {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            t = srcX;
            if (t < 0)
            {
                t += 0xFF;
            }
            t >>= 8;
            pt.x = pos - t;
        }
        else
        {
            pos = obj->posX;
            t = srcX;
            if (t < 0)
            {
                t += 0xFF;
            }
            t >>= 8;
            pt.x = pos + t;
        }
        pos = obj->posY;
        t = pt.y;
        if (t < 0)
        {
            t += 0xFF;
        }
        t >>= 8;
        pt.y = pos + t;
        pos = obj->posZ;
        t = pt.z;
        if (t < 0)
        {
            t += 0xFF;
        }
        t >>= 8;
        pt.z = pos + t;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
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
    spriteScale -= shrinkSpeed;
    shrinkSpeed = (shrinkSpeed * 15) / 16;
    rec->unk4 = spriteScale;
    rec->unk6 = spriteScale;
    state = obj->data;
    *state++ = spriteScale;
    *state = shrinkSpeed;
}

/* Point1Obj.flags: the object faces left, so x offsets and angles are mirrored. */
#define POINT1_OBJ_MIRRORED 0x80

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 6/7 each frame),
   spin around the vertical axis (backwards, 4/256 a frame) and are tipped over a quarter turn
   (64/256) around the x axis, while each sprite shrinks by 6/256 a frame; state is 4 words in
   obj->data (scale, scale speed, spin, sprite scale). */
void obj_zoom_model8_turn_rem6(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    s32 spriteScale;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *state;
    s16 *sinTable;
    s16 *cosp;
    s16 *sinp;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 rz;
    s32 t;
    s32 pos;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    spin = *state++;
    spriteScale = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 8; piece++)
    {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* spin around the vertical axis */
        rz = sz;
        cosp = &gCosineTable[spin & 0xFF];
        rz = rz * (*cosp / 0x40);
        sinTable = gSineTable;
        sinp = sinTable + (spin & 0xFF);
        rz = (rz - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tip over a quarter turn around the x axis */
        t = sy;
        t = t * (gCosineTable[64] / 0x40);
        pt.y = (t - (sinTable[64] / 0x40) * rz) / 0x100;
        pt.z = ((rz * (gCosineTable[64] / 0x40)) + ((sinTable[64] / 0x40) * sy)) / 0x100;

        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = rx;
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
            pos = rx;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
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
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 6) / 7;
    spin -= 4;
    spriteScale -= 6;
    rec->unk4 = spriteScale;
    rec->unk6 = spriteScale;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state++ = spin;
    *state = spriteScale;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 2/3 each
   frame), turned by angle 0 around the vertical axis and tipped over a quarter turn (64/256)
   around the x axis so they lie flat; state is 2 words in obj->data (scale, scale speed),
   followed by each piece's offset (x, y, z). */
void obj_zoom_model8_2aa8(struct Point1Obj *obj)
{
    s16 *cosTurn;
    s16 *sinTurn;
    s16 *cosTip;
    s16 *sinTip;
    struct ModelPoint pt;
    struct PartObj *rec;
    s32 scale;
    s32 scaleSpeed;
    u32 *state;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 srcX;
    s32 sx;
    s32 sz;
    s32 rx;
    s32 rz;
    s32 t;
    s32 pos;
    s32 sy;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (piece = 0; piece < 8; piece++)
    {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* turn around the vertical axis (angle 0) */
        t = sz;
        cosTurn = &gCosineTable[0];
        t = t * (*cosTurn / 0x40);
        sinTurn = &gSineTable[0];
        rz = (t - (*sinTurn / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosTurn / 0x40) + (*sinTurn / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tip over a quarter turn around the x axis */
        t = sy;
        cosTip = &gCosineTable[64];
        t = t * (*cosTip / 0x40);
        sinTip = &gSineTable[64];
        pt.y = (t - (*sinTip / 0x40) * rz) / 0x100;
        pt.z = (rz * (*cosTip / 0x40) + ((*sinTip / 0x40) * sy)) / 0x100;

        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = rx;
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
            pos = rx;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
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
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 2) / 3;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   turned by a fixed yaw, tilted by a fixed angle (12/256) and drawn 8 px higher; the record's size
   is set to 0x118. State is 3 words in obj->data (scale, scale speed, yaw). */
void obj_pulse_tilt_turn4(struct Point1Obj *obj)
{
    s16 *cosp;
    s16 *sinp;
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 yaw;
    struct PartObj *rec;
    u32 *state;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 yawIdx;
    s32 t;
    s32 pos;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    yaw = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 4; piece++)
    {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* turn around the vertical axis */
        ry = sz;
        yawIdx = yaw & 0xFF;
        cosp = &gCosineTable[yawIdx];
        ry = ry * (*cosp / 0x40);
        sinp = &gSineTable[yawIdx];
        rz = (ry - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        t = t * (gCosineTable[12] / 0x40);
        ry = (t - (gSineTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * sy)) / 0x100;
        pt.y = ry - 0x800;

        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = rx;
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
            pos = rx;
            if (pos < 0)
            {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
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
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 7) / 8;
    rec->unk4 = 0x118;
    rec->unk6 = 0x118;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state = yaw;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// POINT1_OBJ_MIRRORED is set), then damps the zoom kept in the state to 31/32 of its value.
// State in obj->data: the zoom, then the piece's x, y, z.
void obj_point1_decay31_2f58(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    s32 zoom;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offsetX;
    s32 base;
    s32 offset;

    state = obj->data;
    zoom = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (piece = 0; piece < 1; piece++)
    {
        offsetX = *state++;
        pt.x = offsetX;
        pt.y = *state++;
        pt.z = *state++;
        if (obj->flags & POINT1_OBJ_MIRRORED)
        {
            base = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = base - offset;
        }
        else
        {
            base = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = base + offset;
        }
        base = obj->posY;
        offset = pt.y;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = base + offset;
        base = obj->posZ;
        offset = pt.z;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = base + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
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
    zoom = zoom * 31 / 32;
    state = obj->data;
    *state = zoom;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored
// when the object faces left), then damps the value kept in obj->data[0] to 31/32 of itself.
// State in obj->data: that value, then the piece's x, y, z.
void obj_point1_decay31_3064(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    s32 decay;
    struct PartObj *rec;
    u32 partCount;
    u32 cursorSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pcursor;
    s32 offsetX;
    s32 base;
    s32 offset;

    state = obj->data;
    decay = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    partCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, partCount);
    py = &pt.y;
    pz = &pt.z;
    pcursor = &pt.oam;
    for (piece = 0; piece < 1; piece++)
    {
        offsetX = *state++;
        pt.x = offsetX;
        pt.y = *state++;
        pt.z = *state++;
        if (obj->flags & POINT1_OBJ_MIRRORED)
        {
            base = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = base - offset;
        }
        else
        {
            base = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = base + offset;
        }
        base = obj->posY;
        offset = pt.y;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = base + offset;
        base = obj->posZ;
        offset = pt.z;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = base + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pcursor, partCount, pt.x, pt.y, pt.z << 14, 0, 0);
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
    /* decay * 31 / 32, rounded toward zero */
    offset = (decay << 5) - decay;
    if (offset < 0)
    {
        offset += 0x1F;
    }
    decay = offset >> 5;
    state = obj->data;
    *state = decay;
}

/* Effect update: draws one sprite at the object plus its offset (8.8 fixed point, mirrored in X
   when flag 0x80 is set) and makes it shrink and spin: each frame the sprite scale drops by the
   shrink step plus 6, the step halves and the angle goes back 6/256 of a turn. State is 3 words
   in obj->data (scale, shrink step, angle), followed by the offset (x, y, z). */
void obj_point1_zoom_step_half_3170(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    s32 scale;
    s32 shrink;
    s32 angle;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offX;
    s32 pos;
    s32 ofs;

    state = obj->data;
    scale = *state++;
    shrink = *state++;
    angle = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        offX = *state++;
        pt.x = offX;
        pt.y = *state++;
        pt.z = *state++;
        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            ofs = offX;
            if (ofs < 0)
            {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = pos - ofs;
        }
        else
        {
            pos = obj->posX;
            ofs = offX;
            if (ofs < 0)
            {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = pos + ofs;
        }
        pos = obj->posY;
        ofs = pt.y;
        if (ofs < 0)
        {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = pos + ofs;
        pos = obj->posZ;
        ofs = pt.z;
        if (ofs < 0)
        {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = pos + ofs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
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
    scale = scale - shrink - 6;
    shrink = ((s32)((u32)shrink >> 31) + shrink) >> 1; /* shrink / 2 */
    angle -= 6;
    rec->unk4 = scale;
    rec->unk6 = scale;
    if (obj->flags & 0x80)
    {
        rec->unkC = -angle << 8;
    }
    else
    {
        rec->unkC = angle << 8;
    }
    state = obj->data;
    *state++ = scale;
    *state++ = shrink;
    *state = angle;
}

void obj_point1_zoom_step35_32b8(struct Point1Obj *obj)
{
    struct ModelPoint l;
    s32 zoom;
    u32 *words;
    s32 step;
    s32 phase;
    struct PartObj *rec;
    u32 h;
    u32 saved;
    s32 i;
    s32 *p1;
    s32 *p2;
    struct OamNode **pslot;
    s32 vx;
    s32 pos;
    s32 t;

    words = obj->data;
    zoom = *words++;
    step = *words++;
    phase = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    h = block_flag_byte(rec);
    saved = 0;
    oam_list_rows_b(l.oam, h);
    p1 = &l.y;
    p2 = &l.z;
    pslot = &l.oam;
    for (i = 0; i < 1; i++)
    {
        vx = *words++;
        l.x = vx;
        l.y = *words++;
        l.z = *words++;
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            t = vx;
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
            t = vx;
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
        oam_place_points(pslot, h, l.x, l.y, l.z << 14, 0, 0);
        if (!saved)
        {
            l.oam = gModelCtx->oamCur;
            saved = 1;
        }
    }
    if (saved)
    {
        gModelCtx->oamCur = l.oam;
    }
    zoom = zoom - step + 6;
    step = (step * 3) / 5;
    phase += 6;
    rec->unk6 = rec->unk4 = zoom;
    if (obj->flags & 0x80)
    {
        rec->unkC = -phase << 8;
    }
    else
    {
        rec->unkC = phase << 8;
    }
    words = obj->data;
    *words++ = zoom;
    *words++ = step;
    *words = phase;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when flag
// 0x80 is set) and shrinks the sprite from 1.25x (0x140) by 1/256 per frame. State in obj->data: a word that
// is kept as it is, the age, then the piece's x, y, z.
void obj_point1_rem140_3404(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 keptWord;
    u32 age;
    struct PartObj *rec;
    u32 partCount;
    u32 cursorSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pcursor;
    s32 offsetX;
    s32 base;
    s32 offset;

    state = obj->data;
    keptWord = *state++;
    age = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    partCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, partCount);
    py = &pt.y;
    pz = &pt.z;
    pcursor = &pt.oam;
    for (piece = 0; piece < 1; piece++)
    {
        offsetX = *state++;
        pt.x = offsetX;
        pt.y = *state++;
        pt.z = *state++;
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = base - offset;
        }
        else
        {
            base = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = base + offset;
        }
        base = obj->posY;
        offset = pt.y;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = base + offset;
        base = obj->posZ;
        offset = pt.z;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = base + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pcursor, partCount, pt.x, pt.y, pt.z << 14, 0, 0);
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
    age += 1;
    rec->unk4 = 0x140 - age;
    rec->unk6 = 0x140 - age;
    state = obj->data;
    *state++ = keptWord;
    *state = age;
}
