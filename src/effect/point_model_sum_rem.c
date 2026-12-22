/* Sum-type single points and six- and eight-piece zoom models. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/point1_obj.h"
#include "struct/model_point.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "effect/point_model_sum_rem.h"
#include "system/ram_routines.h"
#include "globals.h"

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when flag
// 0x80 is set) and shrinks the sprite from 1.25x (0x140) by 1/256 per frame. State in obj->data: a word that
// is kept as it is, the age, then the piece's x, y, z.
void obj_point1_rem140(struct Point1Obj *obj)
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

/* Effect update: draws one sprite at its offset (8.8 fixed point) from the object (mirrored
   in X when flag 0x80 is set) while it shrinks by 1/256 a frame from a scale of 0x168; state
   is 2 words in obj->data (unused here, frame count) followed by the sprite's offset (x, y, z). */
void obj_point1_rem168_3644(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 unused;
    u32 frames;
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

    state = obj->data;
    unused = *state++;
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
    frames += 1;
    rec->unk4 = 0x168 - frames;
    rec->unk6 = 0x168 - frames;
    state = obj->data;
    *state++ = unused;
    *state = frames;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when flag
// 0x80 is set) and shrinks the sprite from 1.41x (0x168) by 1/256 per frame. State in obj->data: a word that
// is kept as it is, the age, then the piece's x, y, z.
void obj_point1_rem168_3764(struct Point1Obj *obj)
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
    rec->unk4 = 0x168 - age;
    rec->unk6 = 0x168 - age;
    state = obj->data;
    *state++ = keptWord;
    *state = age;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when flag
// 0x80 is set) and shrinks the sprite from 1.56x (0x190) by 1/256 per frame. State in obj->data: a word that
// is kept as it is, the age, then the piece's x, y, z.
void obj_point1_rem190_3884(struct Point1Obj *obj)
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
    rec->unk4 = 0x190 - age;
    rec->unk6 = 0x190 - age;
    state = obj->data;
    *state++ = keptWord;
    *state = age;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when flag
// 0x80 is set) and shrinks the sprite from 1.56x (0x190) by 1/256 per frame. State in obj->data: a word that
// is kept as it is, the age, then the piece's x, y, z.
void obj_point1_rem190_39a4(struct Point1Obj *obj)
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
    rec->unk4 = 0x190 - age;
    rec->unk6 = 0x190 - age;
    state = obj->data;
    *state++ = keptWord;
    *state = age;
}

/*
 * Effect update: six sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a decaying velocity (2/3 per frame), rotated by yaw
 * angle 0 and pitch angle 64, then drawn around the object (mirrored in X
 * when flag 0x80 is set).
 */
void obj_zoom_model6(struct Point1Obj *obj)
{
    s16 *yawCos;
    s16 *yawSin;
    s16 *pitchCos;
    s16 *pitchSin;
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
    s32 scaledZ;
    s32 yawX;
    s32 pitchY;
    s32 yawZ;
    s32 tmp;
    s32 ofs;
    s32 scaledY;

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
    for (i = 0; i < 6; i++)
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
        tmp = scaledZ;
        yawCos = &gCosineTable[0];
        tmp = tmp * (*yawCos / 0x40);
        yawSin = &gSineTable[0];
        yawZ = (tmp - (*yawSin / 0x40) * scaledX) / 0x100;
        pt.z = yawZ;
        yawX = (scaledX * (*yawCos / 0x40) + (*yawSin / 0x40) * scaledZ) / 0x100;
        pt.x = yawX;

        /* pitch: rotate in the Y/Z plane */
        tmp = scaledY;
        pitchCos = &gCosineTable[64];
        tmp = tmp * (*pitchCos / 0x40);
        pitchSin = &gSineTable[64];
        pitchY = (tmp - (*pitchSin / 0x40) * yawZ) / 0x100;
        pt.y = pitchY;
        pt.z = (yawZ * (*pitchCos / 0x40) + ((*pitchSin / 0x40) * scaledY)) / 0x100;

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
    zoom += zoomVel;
    zoomVel = (zoomVel * 2) / 3;
    state = obj->data;
    *state++ = zoom;
    *state = zoomVel;
}

/*
 * Effect update: eight sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a decaying step (2/3 per frame), rotated by a yaw of angle 0
 * and a pitch of angle 64 (laid flat), then drawn around the object (mirrored
 * in X when flag 0x80 is set).
 */
void obj_zoom_model8(struct Point1Obj *obj)
{
    s16 *yawCos;
    s16 *yawSin;
    s16 *pitchCos;
    s16 *pitchSin;
    struct ModelPoint pt;
    struct PartObj *rec;
    s32 zoom;
    s32 zoomStep;
    u32 *state;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offX;
    s32 scaledX;
    s32 scaledZ;
    s32 yawX;
    s32 yawZ;
    s32 tmp;
    s32 ofs;
    s32 scaledY;

    state = obj->data;
    zoom = *state++;
    zoomStep = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 8; i++)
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
        tmp = scaledZ;
        yawCos = &gCosineTable[0];
        tmp = tmp * (*yawCos / 0x40);
        yawSin = &gSineTable[0];
        yawZ = (tmp - (*yawSin / 0x40) * scaledX) / 0x100;
        pt.z = yawZ;
        yawX = (scaledX * (*yawCos / 0x40) + (*yawSin / 0x40) * scaledZ) / 0x100;
        pt.x = yawX;

        /* pitch: rotate in the Y/Z plane */
        tmp = scaledY;
        pitchCos = &gCosineTable[64];
        tmp = tmp * (*pitchCos / 0x40);
        pitchSin = &gSineTable[64];
        pt.y = (tmp - (*pitchSin / 0x40) * yawZ) / 0x100;
        pt.z = (yawZ * (*pitchCos / 0x40) + ((*pitchSin / 0x40) * scaledY)) / 0x100;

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
    zoom += zoomStep;
    zoomStep = (zoomStep * 2) / 3;
    state = obj->data;
    *state++ = zoom;
    *state = zoomStep;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and grows (or shrinks) the sprite's scale by a constant step each frame.
   obj->data holds the step, the current scale, then the piece's offset (x, y, z). */
void obj_point1_sum_3f2c(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 scaleStep;
    u32 scale;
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
    scaleStep = *state++;
    scale = *state++;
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
    scale += scaleStep;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state++ = scaleStep;
    *state = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and grows (or shrinks) the sprite's scale by a constant step each frame.
   obj->data holds the step, the current scale, then the piece's offset (x, y, z). Same code as
   obj_point1_sum_3f2c, used by another effect. */
void obj_point1_sum_403c(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 scaleStep;
    u32 scale;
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
    scaleStep = *state++;
    scale = *state++;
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
    scale += scaleStep;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state++ = scaleStep;
    *state = scale;
}

void obj_zoom_model6_rem140(struct Point1Obj *obj)
{
    struct ModelPoint l;
    struct PartObj *rec;
    s32 zoom;
    s32 step;
    s32 rem;
    u32 *words;
    u32 h;
    u32 saved;
    s32 i;
    s32 *p1;
    s32 *p2;
    struct OamNode **pslot;
    s32 base;
    s32 y1;
    s32 t;
    s32 pos;
    s32 x1;
    s32 vx;
    s32 y2;
    s32 z1;
    s32 prod;

    words = obj->data;
    zoom = *words++;
    step = *words++;
    rem = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    h = block_flag_byte(rec);
    saved = 0;
    oam_list_rows_b(l.oam, h);
    p1 = &l.y;
    p2 = &l.z;
    pslot = &l.oam;
    for (i = 0; i < 6; i++)
    {
        vx = *words++;
        l.x = vx;
        l.y = *words++;
        l.z = *words++;
        x1 = (vx * zoom) / 0x100;
        l.x = x1;
        y1 = (l.y * zoom) / 0x100;
        l.y = y1;
        z1 = (l.z * zoom) / 0x100;
        l.z = z1;
        t = l.y;
        prod = t * (gCosineTable[64] / 0x40);
        t = 0;
        y2 = (prod - (gSineTable[64] / 0x40) * z1) / 0x100;
        l.y = y2;
        l.z = ((z1 * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * y1)) / 0x100;
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            pos = x1;
            if (pos < 0)
                pos += 0xFF;
            pos >>= 8;
            l.x = base - pos;
        }
        else
        {
            base = obj->posX;
            pos = x1;
            if (pos < 0)
                pos += 0xFF;
            pos >>= 8;
            l.x = base + pos;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera(&l.x, p1, p2, 0);
        oam_place_points(pslot, h, l.x, l.y, l.z << 14, 0, 0);
        if (!saved)
        {
            l.oam = gModelCtx->oamCur;
            saved = 1;
        }
        t = 0;
    }
    if (saved)
        gModelCtx->oamCur = l.oam;
    zoom += step;
    step = (step * 3) / 4;
    rem++;
    rec->unk4 = 0x140 - rem;
    rec->unk6 = 0x140 - rem;
    words = obj->data;
    *words++ = zoom;
    *words++ = step;
    *words = rem;
}

void obj_zoom_model6_rem168(struct Point1Obj *obj)
{
    struct ModelPoint l;
    struct PartObj *rec;
    s32 zoom;
    s32 step;
    s32 rem;
    u32 *words;
    u32 h;
    u32 saved;
    s32 i;
    s32 *p1;
    s32 *p2;
    struct OamNode **pslot;
    s32 base;
    s32 y1;
    s32 t;
    s32 pos;
    s32 x1;
    s32 vx;
    s32 y2;
    s32 z1;
    s32 prod;

    words = obj->data;
    zoom = *words++;
    step = *words++;
    rem = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    h = block_flag_byte(rec);
    saved = 0;
    oam_list_rows_b(l.oam, h);
    p1 = &l.y;
    p2 = &l.z;
    pslot = &l.oam;
    for (i = 0; i < 6; i++)
    {
        vx = *words++;
        l.x = vx;
        l.y = *words++;
        l.z = *words++;
        x1 = (vx * zoom) / 0x100;
        l.x = x1;
        y1 = (l.y * zoom) / 0x100;
        l.y = y1;
        z1 = (l.z * zoom) / 0x100;
        l.z = z1;
        t = l.y;
        prod = t * (gCosineTable[64] / 0x40);
        t = 0;
        y2 = (prod - (gSineTable[64] / 0x40) * z1) / 0x100;
        l.y = y2;
        l.z = ((z1 * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * y1)) / 0x100;
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            pos = x1;
            if (pos < 0)
                pos += 0xFF;
            pos >>= 8;
            l.x = base - pos;
        }
        else
        {
            base = obj->posX;
            pos = x1;
            if (pos < 0)
                pos += 0xFF;
            pos >>= 8;
            l.x = base + pos;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera(&l.x, p1, p2, 0);
        oam_place_points(pslot, h, l.x, l.y, l.z << 14, 0, 0);
        if (!saved)
        {
            l.oam = gModelCtx->oamCur;
            saved = 1;
        }
        t = 0;
    }
    if (saved)
        gModelCtx->oamCur = l.oam;
    zoom += step;
    step = (step * 3) / 4;
    rem++;
    rec->unk4 = 0x168 - rem;
    rec->unk6 = 0x168 - rem;
    words = obj->data;
    *words++ = zoom;
    *words++ = step;
    *words = rem;
}

void obj_zoom_model6_rem190(struct Point1Obj *obj)
{
    struct ModelPoint l;
    struct PartObj *rec;
    s32 zoom;
    s32 step;
    s32 rem;
    u32 *words;
    u32 h;
    u32 saved;
    s32 i;
    s32 *p1;
    s32 *p2;
    struct OamNode **pslot;
    s32 base;
    s32 y1;
    s32 t;
    s32 pos;
    s32 x1;
    s32 vx;
    s32 y2;
    s32 z1;
    s32 prod;

    words = obj->data;
    zoom = *words++;
    step = *words++;
    rem = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    h = block_flag_byte(rec);
    saved = 0;
    oam_list_rows_b(l.oam, h);
    p1 = &l.y;
    p2 = &l.z;
    pslot = &l.oam;
    for (i = 0; i < 6; i++)
    {
        vx = *words++;
        l.x = vx;
        l.y = *words++;
        l.z = *words++;
        x1 = (vx * zoom) / 0x100;
        l.x = x1;
        y1 = (l.y * zoom) / 0x100;
        l.y = y1;
        z1 = (l.z * zoom) / 0x100;
        l.z = z1;
        t = l.y;
        prod = t * (gCosineTable[64] / 0x40);
        t = 0;
        y2 = (prod - (gSineTable[64] / 0x40) * z1) / 0x100;
        l.y = y2;
        l.z = ((z1 * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * y1)) / 0x100;
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            pos = x1;
            if (pos < 0)
                pos += 0xFF;
            pos >>= 8;
            l.x = base - pos;
        }
        else
        {
            base = obj->posX;
            pos = x1;
            if (pos < 0)
                pos += 0xFF;
            pos >>= 8;
            l.x = base + pos;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera(&l.x, p1, p2, 0);
        oam_place_points(pslot, h, l.x, l.y, l.z << 14, 0, 0);
        if (!saved)
        {
            l.oam = gModelCtx->oamCur;
            saved = 1;
        }
        t = 0;
    }
    if (saved)
        gModelCtx->oamCur = l.oam;
    zoom += step;
    step = (step * 3) / 4;
    rem++;
    rec->unk4 = 0x190 - rem;
    rec->unk6 = 0x190 - rem;
    words = obj->data;
    *words++ = zoom;
    *words++ = step;
    *words = rem;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set) and grows its scale by a constant speed
 * every frame. State in obj->data: the scale speed, the scale, then the offset (x, y, z).
 */
void obj_point1_sum_46f8(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 scaleStep;
    u32 scale;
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
    scaleStep = *state++;
    scale = *state++;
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
        /* bit 7: mirrored */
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
    scale += scaleStep;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state++ = scaleStep;
    *state = scale;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set) and grows it: the scale goes up by a
 * fixed step every frame. State in obj->data: the scale step, the scale, then
 * the offset (x, y, z).
 */
void obj_point1_sum_4808(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 scaleStep;
    u32 scale;
    struct PartObj *rec;
    u32 partCount;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offsetX;
    s32 pos;
    s32 ofs;

    state = obj->data;
    scaleStep = *state++;
    scale = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    partCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, partCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (piece = 0; piece < 1; piece++)
    {
        offsetX = *state++;
        pt.x = offsetX;
        pt.y = *state++;
        pt.z = *state++;
        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            ofs = offsetX;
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
            ofs = offsetX;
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
        oam_place_points(pmodel, partCount, pt.x, pt.y, pt.z << 14, 0, 0);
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
    scale += scaleStep;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state++ = scaleStep;
    *state = scale;
}
