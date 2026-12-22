/* Zoom and shrink point-model effects in their OAM size variants, with the spawn functions for
 * the zoom and shrink effects. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/model_point.h"
#include "struct/point1_obj.h"
#include "point1_obj.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "effect/particle_points.h"
#include "effect/point_model_shrink_oam.h"
#include "effect/point_model_zoom_grow_spin.h"
#include "system/ram_routines.h"
#include "globals.h"

#define OBJ_FLAG_FLIP_X 0x80 /* the piece offsets are mirrored in x */
#define TILT_ANGLE 16       /* the tilt around the x axis, in 1/256 turns */

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// flag 0x80 is set) and shrinks the sprite from 1:1 by one more 1/256 step each frame (scale
// 0x100 - frames). State in obj->data: the frame count, then the piece's x, y, z.
void obj_point_shrink_5b20(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 frames;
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
    frames = *state++;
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
    frames++;
    rec->unk4 = 0x100 - frames;
    rec->unk6 = 0x100 - frames;
    state = obj->data;
    *state = frames;
}

/* Effect update: draws one sprite piece at the object's position plus an 8.8 fixed point offset (x mirrored
   when flag 0x80 is set) and shrinks the sprite from 1.25x by 1/256 per frame. obj->data holds the age,
   then the piece's offset (x, y, z). */
void obj_point_shrink140_5c34(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 age;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offX;
    s32 base;
    s32 ofs;

    state = obj->data;
    age = *state++;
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
        offX = *state++;
        pt.x = offX;
        pt.y = *state++;
        pt.z = *state++;
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0)
            {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base - ofs;
        }
        else
        {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0)
            {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base + ofs;
        }
        base = obj->posY;
        ofs = pt.y;
        if (ofs < 0)
        {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = base + ofs;
        base = obj->posZ;
        ofs = pt.z;
        if (ofs < 0)
        {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = base + ofs;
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
    age++;
    rec->unk4 = 0x140 - age;
    rec->unk6 = 0x140 - age;
    state = obj->data;
    *state = age;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and shrinks the sprite from 1.5x by 1/256 per frame (scale 0x180 - age).
   obj->data holds the age, then the piece's offset (x, y, z). */
void obj_point_shrink180_5d48(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 age;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offX;
    s32 base;
    s32 ofs;

    state = obj->data;
    age = *state++;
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
        offX = *state++;
        pt.x = offX;
        pt.y = *state++;
        pt.z = *state++;
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0)
            {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base - ofs;
        }
        else
        {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0)
            {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base + ofs;
        }
        base = obj->posY;
        ofs = pt.y;
        if (ofs < 0)
        {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = base + ofs;
        base = obj->posZ;
        ofs = pt.z;
        if (ofs < 0)
        {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = base + ofs;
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
    age++;
    rec->unk4 = 0x180 - age;
    rec->unk6 = 0x180 - age;
    state = obj->data;
    *state = age;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and shrinks the sprite from 1.75x by 1/256 per frame (scale 0x1C0 - age).
   obj->data holds the age, then the piece's offset (x, y, z). */
void obj_point_shrink1c0_5e5c(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 age;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offX;
    s32 base;
    s32 ofs;

    state = obj->data;
    age = *state++;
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
        offX = *state++;
        pt.x = offX;
        pt.y = *state++;
        pt.z = *state++;
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0)
            {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base - ofs;
        }
        else
        {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0)
            {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base + ofs;
        }
        base = obj->posY;
        ofs = pt.y;
        if (ofs < 0)
        {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = base + ofs;
        base = obj->posZ;
        ofs = pt.z;
        if (ofs < 0)
        {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = base + ofs;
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
    age++;
    rec->unk4 = 0x1C0 - age;
    rec->unk6 = 0x1C0 - age;
    state = obj->data;
    *state = age;
}

/*
 * One frame of an object made of five pieces that grows (scale), spins about the vertical axis
 * (angle, +6 per frame), tilts around x and turns around z. Each piece's point is scaled, rotated
 * with the sine/cosine tables (256 steps a turn), placed at the object's position and written as
 * an OAM point. The object's data holds the state: scale, scaleSpeed, sizeAcc, frame, angle. The
 * sprite's scale follows sizeAcc; the object faces left when flags bit 7 is set.
 */
void obj_zoom_spin5_size100_5f70(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 sizeAcc;
    s32 frame;
    s32 angle;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *pyOut;
    s32 *pzOut;
    struct OamNode **pmodelOut;
    u32 *data;
    s16 *cosTab;
    s16 *cosPtr;
    s16 *sinPtr;
    s32 px;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 x2;
    s32 t;
    s32 dxPix;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sizeAcc = *data++;
    frame = *data++;
    angle = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    pyOut = &pt.y;
    pzOut = &pt.z;
    pmodelOut = &pt.oam;
    for (piece = 0; piece < 5; piece++)
    {
        px = *data++;
        pt.x = px;
        pt.y = *data++;
        pt.z = *data++;
        sx = (px * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* spin about the vertical axis */
        rz = sz;
        cosTab = gCosineTable;
        cosPtr = cosTab + (angle & 0xFF);
        rz = rz * (*cosPtr / 0x40);
        sinPtr = &gSineTable[angle & 0xFF];
        rz = (rz - (*sinPtr / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosPtr / 0x40) + (*sinPtr / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        t = t * (gCosineTable[16] / 0x40);
        ry = (t - (gSineTable[16] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = (rz * (gCosineTable[16] / 0x40) + (gSineTable[16] / 0x40) * sy) / 0x100;
        /* turn around the z axis */
        t = rx;
        t = t * (gCosineTable[36] / 0x40);
        x2 = (t - (gSineTable[36] / 0x40) * ry) / 0x100;
        pt.x = x2;
        pt.y = (ry * (gCosineTable[36] / 0x40) + (gSineTable[36] / 0x40) * rx) / 0x100;

        if (obj->flags & 0x80)
        {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0)
            {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t - dxPix;
        }
        else
        {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0)
            {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t + dxPix;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, pyOut, pzOut, 0);
        oam_place_points(pmodelOut, attr, pt.x, pt.y, pt.z << 14, 0, 0);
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
    scaleSpeed = (scaleSpeed * 3) / 4;
    sizeAcc += frame;
    frame++;
    angle += 6;
    rec->unkC = ((obj->flags & 0x80) ? -sizeAcc : sizeAcc) / 8 << 8;
    rec->unk4 = 0x100 - sizeAcc;
    rec->unk6 = 0x100 - sizeAcc;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = sizeAcc;
    *data++ = frame;
    *data = angle;
}

/*
 * One frame of an object made of five pieces that grows (scale), spins about the vertical axis
 * (angle, +6 per frame), tilts around x and turns around z. Each piece's point is scaled, rotated
 * with the sine/cosine tables (256 steps a turn), placed at the object's position and written as
 * an OAM point. The object's data holds the state: scale, scaleSpeed, sizeAcc, frame, angle. The
 * sprite's scale follows sizeAcc (ending at 0x1C0); the object faces left when flags bit 7 is set.
 */
void obj_zoom_spin5_size1c0_6260(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 sizeAcc;
    s32 frame;
    s32 angle;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *pyOut;
    s32 *pzOut;
    struct OamNode **pmodelOut;
    u32 *data;
    s16 *cosTab;
    s16 *cosPtr;
    s16 *sinPtr;
    s32 px;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 x2;
    s32 t;
    s32 dxPix;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sizeAcc = *data++;
    frame = *data++;
    angle = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    pyOut = &pt.y;
    pzOut = &pt.z;
    pmodelOut = &pt.oam;
    for (piece = 0; piece < 5; piece++)
    {
        px = *data++;
        pt.x = px;
        pt.y = *data++;
        pt.z = *data++;
        sx = (px * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* spin about the vertical axis */
        rz = sz;
        cosTab = gCosineTable;
        cosPtr = cosTab + (angle & 0xFF);
        rz = rz * (*cosPtr / 0x40);
        sinPtr = &gSineTable[angle & 0xFF];
        rz = (rz - (*sinPtr / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosPtr / 0x40) + (*sinPtr / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        t = t * (gCosineTable[16] / 0x40);
        ry = (t - (gSineTable[16] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = (rz * (gCosineTable[16] / 0x40) + (gSineTable[16] / 0x40) * sy) / 0x100;
        /* turn around the z axis */
        t = rx;
        t = t * (gCosineTable[36] / 0x40);
        x2 = (t - (gSineTable[36] / 0x40) * ry) / 0x100;
        pt.x = x2;
        pt.y = (ry * (gCosineTable[36] / 0x40) + (gSineTable[36] / 0x40) * rx) / 0x100;

        if (obj->flags & 0x80)
        {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0)
            {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t - dxPix;
        }
        else
        {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0)
            {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t + dxPix;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, pyOut, pzOut, 0);
        oam_place_points(pmodelOut, attr, pt.x, pt.y, pt.z << 14, 0, 0);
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
    scaleSpeed = (scaleSpeed * 3) / 4;
    sizeAcc += frame;
    frame++;
    angle += 6;
    rec->unkC = ((obj->flags & 0x80) ? -sizeAcc : sizeAcc) / 8 << 8;
    rec->unk4 = 0x1C0 - sizeAcc;
    rec->unk6 = 0x1C0 - sizeAcc;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = sizeAcc;
    *data++ = frame;
    *data = angle;
}

// Effect update: five sprite pieces spin about the vertical axis, tilt and turn in 3D, and are drawn
// around the object's position (mirrored in x with OBJ_FLAG_FLIP_X). The effect zooms out from a
// 2x size: its scale and shrink step grow each frame and its angle keeps spinning. obj->data holds,
// in order, scale, scaleSpeed, shrink, shrinkSpeed and spin, then the five pieces' offsets (x, y, z).
void obj_zoom_spin5_size200_6550(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 shrink;
    s32 shrinkSpeed;
    s32 spin;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *data;
    s16 *cosTable;
    s16 *cosp;
    s16 *sinp;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 turnX;
    s32 tmp;
    s32 offsetX;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    spin = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (piece = 0; piece < 5; piece++)
    {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* spin about the vertical axis */
        rz = sz;
        cosTable = gCosineTable;
        cosp = cosTable + (spin & 0xFF);
        rz = rz * (*cosp / 0x40);
        sinp = &gSineTable[spin & 0xFF];
        rz = (rz - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        tmp = sy;
        tmp = tmp * (gCosineTable[TILT_ANGLE] / 0x40);
        ry = (tmp - (gSineTable[TILT_ANGLE] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = (rz * (gCosineTable[TILT_ANGLE] / 0x40) + (gSineTable[TILT_ANGLE] / 0x40) * sy) / 0x100;
        /* turn around the z axis (36 here, not TURN_ANGLE) */
        tmp = rx;
        tmp = tmp * (gCosineTable[36] / 0x40);
        turnX = (tmp - (gSineTable[36] / 0x40) * ry) / 0x100;
        pt.x = turnX;
        pt.y = (ry * (gCosineTable[36] / 0x40) + (gSineTable[36] / 0x40) * rx) / 0x100;

        if (obj->flags & OBJ_FLAG_FLIP_X)
        {
            tmp = obj->posX;
            offsetX = turnX;
            if (offsetX < 0)
            {
                offsetX += 0xFF;
            }
            offsetX >>= 8;
            pt.x = tmp - offsetX;
        }
        else
        {
            tmp = obj->posX;
            offsetX = turnX;
            if (offsetX < 0)
            {
                offsetX += 0xFF;
            }
            offsetX >>= 8;
            pt.x = tmp + offsetX;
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
    scaleSpeed = (scaleSpeed * 4) / 5;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    rec->unkC = ((obj->flags & OBJ_FLAG_FLIP_X) ? -shrink : shrink) / 8 << 8;
    rec->unk4 = 0x200 - shrink;
    rec->unk6 = 0x200 - shrink;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

#define TURN_ANGLE 32       /* the turn around the z axis, in 1/256 turns */

extern const u8 gStartDataObjZoomSpin4Size1806b24[];
extern const u8 gStartDataObjZoomSpin56e14[];
extern const u8 gStartDataObjZoomSpin57104[];
extern const u8 gStartDataObjZoomSpin5736c[];
extern const u8 gStartDataObjZoomSpin675d4[];
extern const u8 gStartObjZoomGrow23d00[];
extern const u8 gStartObjZoomSpin43a98[];
extern const u8 gStartObjZoomSpin455d0[];
extern const u8 gStartObjZoomSpin544b8[];
extern const u8 gStartObjZoomSpin54794[];
extern const u8 gStartObjZoomSpin5Size1005f70[];
extern const u8 gStartObjZoomSpin5Size140683c[];
extern const u8 gStartObjZoomSpin5Size1c06260[];
extern const u8 gStartObjZoomSpin5Size2006550[];
extern const u8 gStartObjZoomSpin64a70[];
extern const u8 gStartObjZoomTilt542d8[];
extern const u8 gStartObjZoomTilt658c0[];
extern const u8 gPointShrinkStartData[];
extern const u8 gPointShrinkPieceData[];
extern const u8 gPointFixedStartData[];
extern const u8 gPointFixed3fdStartData[];
extern const u8 gPointFixedStartEntryB[];
extern const u8 gPointFixedStartEntryA[];
extern const u8 gPointShrinkStartEntryD[];
extern const u8 gPointShrinkStartEntryC[];
extern const u8 gPointShrinkStartEntryB[];
extern const u8 gPointShrinkMidStartEntry[];
extern const u8 gPointShrinkFastStartEntry[];
extern const u8 gPointFixedSpinStartEntry[];
extern const u8 gPointShrinkWideStartEntry[];
extern const u8 gPointShrinkSlowStartEntry[];
extern const u8 gPointShrink140StartEntry[];
extern const u8 gPointShrink180StartEntryB[];
extern const u8 gPointShrink1c0StartEntry[];

// Effect update: five sprite pieces spin about the vertical axis, tilt and turn in 3D, and are drawn
// around the object's position (mirrored in x with OBJ_FLAG_FLIP_X). The effect zooms out from a
// 1.25x size: its scale and shrink step grow each frame and its angle keeps spinning. obj->data holds,
// in order, scale, scaleSpeed, shrink, shrinkSpeed and spin, then the five pieces' offsets (x, y, z).
void obj_zoom_spin5_size140_683c(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 shrink;
    s32 shrinkSpeed;
    s32 spin;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *data;
    s16 *cosTable;
    s16 *cosp;
    s16 *sinp;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 turnX;
    s32 tmp;
    s32 offsetX;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    spin = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (piece = 0; piece < 5; piece++)
    {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* spin about the vertical axis */
        rz = sz;
        cosTable = gCosineTable;
        cosp = cosTable + (spin & 0xFF);
        rz = rz * (*cosp / 0x40);
        sinp = &gSineTable[spin & 0xFF];
        rz = (rz - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        tmp = sy;
        tmp = tmp * (gCosineTable[TILT_ANGLE] / 0x40);
        ry = (tmp - (gSineTable[TILT_ANGLE] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = (rz * (gCosineTable[TILT_ANGLE] / 0x40) + (gSineTable[TILT_ANGLE] / 0x40) * sy) / 0x100;
        /* turn around the z axis */
        tmp = rx;
        tmp = tmp * (gCosineTable[TURN_ANGLE] / 0x40);
        turnX = (tmp - (gSineTable[TURN_ANGLE] / 0x40) * ry) / 0x100;
        pt.x = turnX;
        pt.y = (ry * (gCosineTable[TURN_ANGLE] / 0x40) + (gSineTable[TURN_ANGLE] / 0x40) * rx) / 0x100;

        if (obj->flags & OBJ_FLAG_FLIP_X)
        {
            tmp = obj->posX;
            offsetX = turnX;
            if (offsetX < 0)
            {
                offsetX += 0xFF;
            }
            offsetX >>= 8;
            pt.x = tmp - offsetX;
        }
        else
        {
            tmp = obj->posX;
            offsetX = turnX;
            if (offsetX < 0)
            {
                offsetX += 0xFF;
            }
            offsetX >>= 8;
            pt.x = tmp + offsetX;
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
    scaleSpeed = scaleSpeed / 2;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    rec->unkC = ((obj->flags & OBJ_FLAG_FLIP_X) ? -shrink : shrink) / 8 << 8;
    rec->unk4 = 0x140 - shrink;
    rec->unk6 = 0x140 - shrink;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

void obj_zoom_spin4_size180_6b24(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 sizeAcc;
    s32 frame;
    s32 angle;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *pyOut;
    s32 *pzOut;
    struct OamNode **pmodelOut;
    u32 *data;
    s16 *cosTab;
    s16 *cosPtr;
    s16 *sinPtr;
    s32 px;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 x2;
    s32 t;
    s32 dxPix;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    sizeAcc = *data++;
    frame = *data++;
    angle = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    pyOut = &pt.y;
    pzOut = &pt.z;
    pmodelOut = &pt.oam;
    for (piece = 0; piece < 4; piece++)
    {
        px = *data++;
        pt.x = px;
        pt.y = *data++;
        pt.z = *data++;
        sx = (px * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        rz = sz;
        cosTab = gCosineTable;
        cosPtr = cosTab + (angle & 0xFF);
        rz = rz * (*cosPtr / 0x40);
        sinPtr = &gSineTable[angle & 0xFF];
        rz = (rz - (*sinPtr / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosPtr / 0x40) + (*sinPtr / 0x40) * sz) / 0x100;
        pt.x = rx;
        t = sy;
        t = t * (gCosineTable[16] / 0x40);
        ry = (t - (gSineTable[16] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = (rz * (gCosineTable[16] / 0x40) + (gSineTable[16] / 0x40) * sy) / 0x100;
        t = rx;
        t = t * (gCosineTable[32] / 0x40);
        x2 = (t - (gSineTable[32] / 0x40) * ry) / 0x100;
        pt.x = x2;
        pt.y = (ry * (gCosineTable[32] / 0x40) + (gSineTable[32] / 0x40) * rx) / 0x100;

        if (obj->flags & 0x80)
        {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0)
            {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t - dxPix;
        }
        else
        {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0)
            {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t + dxPix;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, pyOut, pzOut, 0);
        oam_place_points(pmodelOut, attr, pt.x, pt.y, pt.z << 14, 0, 0);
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
    scaleSpeed = (scaleSpeed * 3) / 4;
    sizeAcc += frame;
    frame++;
    angle += 6;
    rec->unkC = ((obj->flags & 0x80) ? -sizeAcc : sizeAcc) / 8 << 8;
    rec->unk4 = 0x180 - sizeAcc;
    rec->unk6 = 0x180 - sizeAcc;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = sizeAcc;
    *data++ = frame;
    *data = angle;
}

// Effect update: five sprite pieces spin about the vertical axis, tilt and turn in 3D, and are drawn
// around the object's position (mirrored in x with OBJ_FLAG_FLIP_X). The whole effect zooms out: its
// scale and shrink step grow each frame and its angle keeps spinning. obj->data holds, in order,
// scale, scaleSpeed, shrink, shrinkSpeed and spin, then the five pieces' offsets (x, y, z).
void obj_zoom_spin5_6e14(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 shrink;
    s32 shrinkSpeed;
    s32 spin;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *data;
    s16 *cosTable;
    s16 *cosp;
    s16 *sinp;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 turnX;
    s32 tmp;
    s32 offsetX;

    data = obj->data;
    scale = *data++;
    scaleSpeed = *data++;
    shrink = *data++;
    shrinkSpeed = *data++;
    spin = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (piece = 0; piece < 5; piece++)
    {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;
        /* spin about the vertical axis */
        rz = sz;
        cosTable = gCosineTable;
        cosp = cosTable + (spin & 0xFF);
        rz = rz * (*cosp / 0x40);
        sinp = &gSineTable[spin & 0xFF];
        rz = (rz - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        tmp = sy;
        tmp = tmp * (gCosineTable[TILT_ANGLE] / 0x40);
        ry = (tmp - (gSineTable[TILT_ANGLE] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = (rz * (gCosineTable[TILT_ANGLE] / 0x40) + (gSineTable[TILT_ANGLE] / 0x40) * sy) / 0x100;
        /* turn around the z axis */
        tmp = rx;
        tmp = tmp * (gCosineTable[TURN_ANGLE] / 0x40);
        turnX = (tmp - (gSineTable[TURN_ANGLE] / 0x40) * ry) / 0x100;
        pt.x = turnX;
        pt.y = (ry * (gCosineTable[TURN_ANGLE] / 0x40) + (gSineTable[TURN_ANGLE] / 0x40) * rx) / 0x100;

        if (obj->flags & OBJ_FLAG_FLIP_X)
        {
            tmp = obj->posX;
            offsetX = turnX;
            if (offsetX < 0)
            {
                offsetX += 0xFF;
            }
            offsetX >>= 8;
            pt.x = tmp - offsetX;
        }
        else
        {
            tmp = obj->posX;
            offsetX = turnX;
            if (offsetX < 0)
            {
                offsetX += 0xFF;
            }
            offsetX >>= 8;
            pt.x = tmp + offsetX;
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
    scaleSpeed = (scaleSpeed * 3) / 4;
    shrink += shrinkSpeed;
    shrinkSpeed++;
    spin += 6;
    rec->unkC = ((obj->flags & OBJ_FLAG_FLIP_X) ? -shrink : shrink) / 8 << 8;
    rec->unk4 = 0x1C0 - shrink;
    rec->unk6 = 0x1C0 - shrink;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

/*
 * Draws a spinning burst of 5 sprites. obj->data holds the burst's scale, scale velocity and
 * spin angle, then 5 x/y/z points. Each point is scaled by scale/256, rotated about the
 * vertical axis by the spin angle, tilted by a fixed angle (32/256 of a turn), raised by 8 px,
 * mirrored when the object is flipped, offset by the object's position and placed on screen
 * through the camera. Afterwards the burst grows by its velocity (which decays by 3/4) and spins on.
 */
void obj_zoom_spin5_7104(struct Point1Obj *obj)
{
    s16 *cosEntry;
    s16 *sinEntry;
    struct ModelPoint pt;
    s32 scaleVel;
    s32 spin;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 scale;
    u32 *data;
    s32 srcX;
    s32 sz;
    s32 sx;
    s32 sy;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 tz;
    s32 tmp;
    s32 offs;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    spin = *data++;
    pt.oam = obj->rec->model;
    pieceCount = block_flag_byte(obj->rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 5; i++)
    {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;

        /* scale */
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;

        /* spin about the vertical axis */
        ry = sz;
        cosEntry = &gCosineTable[spin & 0xFF];
        ry = ry * (*cosEntry / 0x40);
        sinEntry = &gSineTable[spin & 0xFF];
        rz = (ry - (*sinEntry / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosEntry / 0x40) + (*sinEntry / 0x40) * sz) / 0x100;
        pt.x = rx;

        /* fixed tilt towards the camera */
        tmp = sy;
        tmp = tmp * (gCosineTable[32] / 0x40);
        ry = (tmp - (gSineTable[32] / 0x40) * rz) / 0x100;
        pt.y = ry;
        tz = (rz * (gCosineTable[32] / 0x40) + (gSineTable[32] / 0x40) * sy) / 0x100;
        pt.z = tz;
        pt.y = ry - 0x800;

        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offs = rx;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp - offs;
        }
        else
        {
            tmp = obj->posX;
            offs = rx;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp + offs;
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
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    spin += 2;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/*
 * Draws a spinning burst of 5 sprites, the same way as obj_zoom_spin5_7104 (a second copy the
 * game keeps for another effect). obj->data holds the burst's scale, scale velocity and spin
 * angle, then 5 x/y/z points. Each point is scaled by scale/256, rotated about the vertical axis
 * by the spin angle, tilted by a fixed angle (32/256 of a turn), raised by 8 px, mirrored when
 * the object is flipped, offset by the object's position and placed on screen through the
 * camera. Afterwards the burst grows by its velocity (which decays by 3/4) and spins on.
 */
void obj_zoom_spin5_736c(struct Point1Obj *obj)
{
    s16 *cosEntry;
    s16 *sinEntry;
    struct ModelPoint pt;
    s32 scaleVel;
    s32 spin;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 scale;
    u32 *data;
    s32 srcX;
    s32 sz;
    s32 sx;
    s32 sy;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 tz;
    s32 tmp;
    s32 offs;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    spin = *data++;
    pt.oam = obj->rec->model;
    pieceCount = block_flag_byte(obj->rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 5; i++)
    {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;

        /* scale */
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;

        /* spin about the vertical axis */
        ry = sz;
        cosEntry = &gCosineTable[spin & 0xFF];
        ry = ry * (*cosEntry / 0x40);
        sinEntry = &gSineTable[spin & 0xFF];
        rz = (ry - (*sinEntry / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosEntry / 0x40) + (*sinEntry / 0x40) * sz) / 0x100;
        pt.x = rx;

        /* fixed tilt towards the camera */
        tmp = sy;
        tmp = tmp * (gCosineTable[32] / 0x40);
        ry = (tmp - (gSineTable[32] / 0x40) * rz) / 0x100;
        pt.y = ry;
        tz = (rz * (gCosineTable[32] / 0x40) + (gSineTable[32] / 0x40) * sy) / 0x100;
        pt.z = tz;
        pt.y = ry - 0x800;

        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offs = rx;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp - offs;
        }
        else
        {
            tmp = obj->posX;
            offs = rx;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp + offs;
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
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    spin += 2;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/*
 * Draws a spinning burst of 6 sprites. obj->data holds the burst's scale, scale velocity and
 * spin angle, then 6 x/y/z points. Each point is scaled by scale/256, rotated about the
 * vertical axis by the spin angle, tilted by a fixed angle (32/256 of a turn), raised by 8 px,
 * mirrored when the object is flipped, offset by the object's position and placed on screen
 * through the camera. Afterwards the burst grows by its velocity (which decays by 3/4) and spins on.
 */
void obj_zoom_spin6_75d4(struct Point1Obj *obj)
{
    s16 *cosEntry;
    s16 *sinEntry;
    struct ModelPoint pt;
    s32 scaleVel;
    s32 spin;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 scale;
    u32 *data;
    s32 srcX;
    s32 sz;
    s32 sx;
    s32 sy;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 tz;
    s32 tmp;
    s32 offs;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    spin = *data++;
    pt.oam = obj->rec->model;
    pieceCount = block_flag_byte(obj->rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 6; i++)
    {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;

        /* scale */
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (pt.y * scale) / 0x100;
        pt.y = sy;
        sz = (pt.z * scale) / 0x100;
        pt.z = sz;

        /* spin about the vertical axis */
        ry = sz;
        cosEntry = &gCosineTable[spin & 0xFF];
        ry = ry * (*cosEntry / 0x40);
        sinEntry = &gSineTable[spin & 0xFF];
        rz = (ry - (*sinEntry / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosEntry / 0x40) + (*sinEntry / 0x40) * sz) / 0x100;
        pt.x = rx;

        /* fixed tilt towards the camera */
        tmp = sy;
        tmp = tmp * (gCosineTable[32] / 0x40);
        ry = (tmp - (gSineTable[32] / 0x40) * rz) / 0x100;
        pt.y = ry;
        tz = (rz * (gCosineTable[32] / 0x40) + (gSineTable[32] / 0x40) * sy) / 0x100;
        pt.z = tz;
        pt.y = ry - 0x800;

        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offs = rx;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp - offs;
        }
        else
        {
            tmp = obj->posX;
            offs = rx;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp + offs;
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
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    spin += 2;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/* Spawns the zoom-spin6 effect (obj_zoom_spin6_75d4, 6 points, start data gStartDataObjZoomSpin675d4) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_spin6_75d4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin6_75d4, 0x2080, 3, 0, 6, flag, flag,
                 (u32 *)gStartDataObjZoomSpin675d4, 3);
}

/* Spawns the zoom-and-spin effect obj_zoom_spin5_736c at (x, y, z). flag goes to both of fx_obj_spawn's
   flag arguments. */
void spawn_obj_zoom_spin5_736c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_736c, 0x2080, 2, 0, 5, flag, flag,
                 (u32 *)gStartDataObjZoomSpin5736c, 3);
}

/* Spawns the spinning burst of 5 sprites (obj_zoom_spin5_7104, mode 1) at x, y, z, with the start data
 * gStartDataObjZoomSpin57104 (3 entries). flag is passed for both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_spin5_7104(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_7104, 0x2080, 1, 0, 5, flag, flag,
                 (u32 *)gStartDataObjZoomSpin57104, 3);
}

/* Spawns the zoom-spin5 effect (obj_zoom_spin5_6e14, 5 points, start data gStartDataObjZoomSpin56e14) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_spin5_6e14(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_6e14, 0x2080, 1, 0, 5, flag, flag,
                 (u32 *)gStartDataObjZoomSpin56e14, 5);
}

/* Spawns the zoom-spin4 effect at (x, y, z): its object runs obj_zoom_spin4_size180_6b24 on the
 * data in gStartDataObjZoomSpin4Size1806b24. flip mirrors the effect in x. */
void spawn_obj_zoom_spin4_size180_6b24(u32 x, u32 y, u32 z, u32 flip)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin4_size180_6b24, 0x2080, 1, 0, 4, flip, flip,
                 (u32 *)gStartDataObjZoomSpin4Size1806b24, 5);
}

/* Spawns the zoom-spin effect at (x, y, z): its update is obj_zoom_spin5_size140_683c (five spinning
 * pieces, 1.25x start size), set up from gStartObjZoomSpin5Size140683c. flag goes to both flag arguments. */
void spawn_obj_zoom_spin5_size140_683c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_size140_683c, 0x2080, 1, 0, 5, flag, flag,
                 (u32 *)gStartObjZoomSpin5Size140683c, 5);
}

/* Spawns the zoom-spin5 effect obj_zoom_spin5_size200_6550 (5 points, start data gStartObjZoomSpin5Size2006550)
 * at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_spin5_size200_6550(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_size200_6550, 0x207d, 7, 0, 5, flag, flag,
                 (u32 *)gStartObjZoomSpin5Size2006550, 5);
}

/* Spawns the zoom-and-spin effect obj_zoom_spin5_size1c0_6260 at (x, y, z). flag goes to both of
   fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_spin5_size1c0_6260(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_size1c0_6260, 0x207d, 7, 0, 5, flag, flag,
                 (u32 *)gStartObjZoomSpin5Size1c06260, 5);
}

/* Spawns the zoom-spin5 effect obj_zoom_spin5_size100_5f70 (5 points, start data gStartObjZoomSpin5Size1005f70)
 * at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_spin5_size100_5f70(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin5_size100_5f70, 0x207d, 2, 0, 5, flag, flag,
                 (u32 *)gStartObjZoomSpin5Size1005f70, 5);
}

/* Spawns the shrinking point effect (1c0 size) at the given position. */
void spawn_obj_point_shrink1c0_5e5c(u32 posX, u32 posY, u32 posZ, u32 flag)
{
    fx_obj_spawn(posX, posY, posZ, 0, obj_point_shrink1c0_5e5c, 0x2080, 0, 0, 1, flag, flag,
                 (u32 *)gPointShrink1c0StartEntry, 1);
}

/* Spawns a point effect at (x, y, z) that runs obj_point_shrink180_5d48 each frame; `flag` is passed
 * on as both of the effect's flag arguments. */
void spawn_obj_point_shrink180_5d48(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink180_5d48, 0x2080, 0, 0, 1, flag, flag,
                 (u32 *)gPointShrink180StartEntryB, 1);
}

/* Spawns the shrinking point effect (140 size) at (x, y, z). flag is passed on as both of the effect's
 * flag arguments. */
void spawn_obj_point_shrink140_5c34(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink140_5c34, 0x2080, 0, 0, 1, flag, flag,
                 (u32 *)gPointShrink140StartEntry, 1);
}

/* Spawns the shrinking point effect obj_point_shrink_5b20 at (x, y, z). flag is passed on as both of the
 * effect's flag arguments. */
void spawn_obj_point_shrink_5b20(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink_5b20, 0x2080, 0, 0, 1, flag, flag,
                 (u32 *)gPointShrinkSlowStartEntry, 1);
}

/* Spawns the zoom-and-tilt effect obj_zoom_tilt6_58c0 at (x, y, z). flag goes to both of
   fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_tilt6_58c0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_tilt6_58c0, 0x2080, 5, 0, 6, flag, flag, (u32 *)gStartObjZoomTilt658c0,
                 3);
}

/* Spawns the spin-and-zoom effect (4 points, mode 2) at x, y, z with obj_zoom_spin4_55d0 as its step
 * function. flag sets both of the spawned object's flag bits (bit 7 and bit 6). */
void spawn_obj_zoom_spin4_55d0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin4_55d0, 0x2080, 2, 0, 4, flag, flag, (u32 *)gStartObjZoomSpin455d0,
                 5);
}

/* Spawns the wide point-shrink effect obj_point_shrink_wide_54b8 (1 point, start data gPointShrinkWideStartEntry) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_point_shrink_wide_54b8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink_wide_54b8, 0x207d, 9, 0, 1, flag, flag,
                 (u32 *)gPointShrinkWideStartEntry, 1);
}

/* Spawns the fixed-point effect obj_point_fixed_53c4 (one point, no start data) at x, y, z.
 * flag goes to both flag arguments of fx_obj_spawn. */
void spawn_obj_point_fixed_53c4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_fixed_53c4, 0x207c, 9, 0, 1, flag, flag, NULL, 0);
}

/* Spawns the shrinking point effect at (x, y, z): its update is obj_point_shrink200_52b0 (one sprite
 * piece, shrinking each frame), set up from gPointFixedSpinStartEntry. flag goes to both flag arguments. */
void spawn_obj_point_shrink200_52b0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink200_52b0, 0x207f, 1, 0, 1, flag, flag,
                 (u32 *)gPointFixedSpinStartEntry, 1);
}

/* Spawns the point-shrink effect obj_point_shrink200_519c (1 point, start data gPointShrinkFastStartEntry) at x, y, z.
 * flag goes to fx_obj_spawn's first flag argument; the second is 0. */
void spawn_obj_point_shrink200_519c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink200_519c, 0x207e, 1, 0, 1, flag, 0,
                 (u32 *)gPointShrinkFastStartEntry, 1);
}

/* Spawns the shrinking point effect obj_point_shrink180_5088 (1 point, start data gPointShrinkMidStartEntry) at x, y, z.
 * flag goes to both flag arguments of fx_obj_spawn. */
void spawn_obj_point_shrink180_5088(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink180_5088, 0x207f, 1, 0, 1, flag, flag,
                 (u32 *)gPointShrinkMidStartEntry, 1);
}

/* Spawns the point-shrink effect obj_point_shrink180_4f74 (1 point, start data gPointShrinkStartEntryB) at x, y, z.
 * flag goes to fx_obj_spawn's first flag argument; the second flag argument is 0. */
void spawn_obj_point_shrink180_4f74(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink180_4f74, 0x207f, 1, 0, 1, flag, 0,
                 (u32 *)gPointShrinkStartEntryB, 1);
}

/* Spawns the point-shrink effect obj_point_shrink_4e60 (1 point, start data gPointShrinkStartEntryC) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_point_shrink_4e60(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink_4e60, 0x207f, 1, 0, 1, flag, flag,
                 (u32 *)gPointShrinkStartEntryC, 1);
}

/* Spawns the point-shrink effect obj_point_shrink_4d4c (1 point, start data gPointShrinkStartEntryD) at x, y, z.
 * flag goes to the first flag argument of fx_obj_spawn; the second is 0. */
void spawn_obj_point_shrink_4d4c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink_4d4c, 0x207f, 1, 0, 1, flag, 0, (u32 *)gPointShrinkStartEntryD,
                 1);
}

/* Spawns the zoom-spin effect obj_zoom_spin6_4a70 (6 points, start data gStartObjZoomSpin64a70) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_spin6_4a70(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1d, obj_zoom_spin6_4a70, 0x207d, 7, 0, 6, flag, flag,
                 (u32 *)gStartObjZoomSpin64a70, 5);
}

/* Spawns the spin-and-zoom effect (5 points, mode 7, delay 0x1F) at x, y, z with obj_zoom_spin5_4794 as
 * its step function. flag sets both of the spawned object's flag bits (bit 7 and bit 6). */
void spawn_obj_zoom_spin5_4794(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1f, obj_zoom_spin5_4794, 0x207d, 7, 0, 5, flag, flag,
                 (u32 *)gStartObjZoomSpin54794, 5);
}

/* Spawns the zoom-spin effect at (x, y, z) with type 0x19: its update is obj_zoom_spin5_44b8 (five
 * spinning sprite pieces, zooming), set up from gStartObjZoomSpin544b8. flag goes to both flag arguments. */
void spawn_obj_zoom_spin5_44b8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x19, obj_zoom_spin5_44b8, 0x207d, 7, 0, 5, flag, flag,
                 (u32 *)gStartObjZoomSpin544b8, 5);
}

/* Spawns the zoom-tilt5 effect obj_zoom_tilt5_42d8 (5 points, start data gStartObjZoomTilt542d8) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_tilt5_42d8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_tilt5_42d8, 0x2080, 2, 0, 5, flag, flag, (u32 *)gStartObjZoomTilt542d8,
                 2);
}

/* Spawns the fixed point effect obj_point_fixed_41d8 (1 point, start data gPointFixedStartEntryA) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_point_fixed_41d8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_fixed_41d8, 0x208e, 1, 0, 1, flag, flag, (u32 *)gPointFixedStartEntryA,
                 1);
}

/* Spawns a fixed point effect (1 point, mode 2, key 0x207F) at x, y, z with obj_point_fixed_40d8 as its
 * step function. flag sets both of the spawned object's flag bits (bit 7 and bit 6). */
void spawn_obj_point_fixed_40d8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_fixed_40d8, 0x207f, 2, 0, 1, flag, flag, (u32 *)gPointFixedStartEntryB,
                 1);
}

/* Spawns the fixed-point effect obj_point_fixed_3fd8 (1 point, start data gPointFixed3fdStartData) at x, y, z.
 * flag goes to fx_obj_spawn's first flag argument; the second flag argument is 0. */
void spawn_obj_point_fixed_3fd8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_fixed_3fd8, 0x207f, 2, 0, 1, flag, 0, (u32 *)gPointFixed3fdStartData,
                 1);
}

/* Spawns the fixed point effect at (x, y, z): its update is obj_point_fixed_3ed8 (one sprite piece
 * that stays put), set up from gPointFixedStartData. flag goes to both flag arguments. */
void spawn_obj_point_fixed_3ed8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_fixed_3ed8, 0x2092, 0, 0, 1, flag, flag, (u32 *)gPointFixedStartData,
                 1);
}

/* Spawns the zoom-grow2 effect obj_zoom_grow2_3d00 (2 points, start data gStartObjZoomGrow23d00) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_grow2_3d00(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_grow2_3d00, 0x207c, 12, 0, 2, flag, flag, (u32 *)gStartObjZoomGrow23d00,
                 2);
}

/* Spawns the zoom-and-spin effect (four points, table gStartObjZoomSpin43a98) at x, y, z. flag is passed
 * to both flag arguments of fx_obj_spawn. */
void spawn_obj_zoom_spin4_3a98(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin4_3a98, 0x207d, 10, 0, 4, flag, flag, (u32 *)gStartObjZoomSpin43a98,
                 3);
}

/* Spawns the shrinking point effect at (x, y, z): its update is obj_point_shrink180_3978 (sprite
 * pieces that shrink each frame), set up from gPointShrinkPieceData. flag goes to both flag arguments. */
void spawn_obj_point_shrink180_3978(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink180_3978, 0x207d, 0, 0, 1, flag, flag,
                 (u32 *)gPointShrinkPieceData, 2);
}

/* Spawns a shrinking point effect (1 point, mode 0, key 0x207D) at x, y, z with obj_point_shrink180_3858
 * as its step function. flag sets bit 7 of the spawned object's flags; bit 6 stays clear. */
void spawn_obj_point_shrink180_3858(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_shrink180_3858, 0x207d, 0, 0, 1, flag, 0, (u32 *)gPointShrinkStartData,
                 2);
}

extern const u8 gStartObjZoomGrow23678[];
extern const u8 gStartObjZoomGrow23494[];
extern const u8 gStartSpriteListDrawCopy[];
extern const u8 gStartSpriteListDraw[];

// Spawns the zoom-grow effect obj_zoom_grow2_3678 (2 points, start data gStartObjZoomGrow23678) at x, y, z.
// flag goes to both of fx_obj_spawn's flag arguments.
void spawn_obj_zoom_grow2_3678(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_grow2_3678, 0x2080, 3, 0, 2, flag, flag, (u32 *)gStartObjZoomGrow23678,
                 2);
}

/* Spawns the zoom-grow effect (obj_zoom_grow2_3494) at x, y, z, with flag set on both of its flag bits. */
void spawn_obj_zoom_grow2_3494(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_grow2_3494, 0x2080, 2, 0, 2, flag, flag, (u32 *)gStartObjZoomGrow23494,
                 2);
}

/* Spawns the copy of sprite_list_draw (sprite_list_draw_copy, 2 points, start data gStartSpriteListDrawCopy)
 * at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_sprite_list_draw_copy(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, sprite_list_draw_copy, 0x2080, 1, 0, 2, flag, flag,
                 (u32 *)gStartSpriteListDrawCopy, 2);
}

/* Spawns the sprite-list draw effect at the given position. */
void spawn_sprite_list_draw(u32 posX, u32 posY, u32 posZ, u32 flag)
{
    fx_obj_spawn(posX, posY, posZ, 0, sprite_list_draw, 0x2080, 0, 0, 2, flag, flag,
                 (u32 *)gStartSpriteListDraw, 2);
}

// One-point effect that grows: draws its sprite at the model's one point (8.8 fixed point
// offset from the object, mirrored when it faces left), and every frame the scale kept in
// obj->data grows by 0x40 (1/4) and becomes the sprite's X and Y scale.
void obj_point_grow_814c(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *words;
    struct PartObj *rec;
    u32 oamFlags;
    u32 modelSaved;
    s32 i;
    s32 *pY;
    s32 *pZ;
    struct OamNode **pModel;
    s32 px;
    s32 pos;
    s32 t;
    u32 size;

    // State: the size word in obj->data, followed by the point.
    words = obj->data;
    size = *words++;
    rec = obj->rec;
    pt.oam = rec->model;
    oamFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, oamFlags);
    pY = &pt.y;
    pZ = &pt.z;
    pModel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        // The point's offset from the object.
        px = *words++;
        pt.x = px;
        pt.y = *words++;
        pt.z = *words++;
        if (obj->flags & POINT1_OBJ_MIRRORED)
        {
            pos = obj->posX;
            t = px;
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
            t = px;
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
    size += 0x40;
    rec->unk4 = size;
    rec->unk6 = size;
    words = obj->data;
    *words = size;
}
