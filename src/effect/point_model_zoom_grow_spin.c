/* Sprite-list draw and the zoom-grow and zoom-spin point-model updates, with single points and
 * four- to six-piece bursts. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/point1_obj.h"
#include "struct/model_point.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "point1_obj.h"
#include "system/ram_routines.h"
#include "effect/point_model_zoom_grow_spin.h"
#include "globals.h"

/* Draws a two-point sprite object. data[0] is its scale (8.8 fixed point) and data[1] the scale's
 * velocity. Each point is scaled, rotated with the table entries at index 0, offset by the object's
 * position and placed through the camera. Then the scale grows by its velocity and the velocity
 * decays by a quarter. */
void sprite_list_draw(struct Point1Obj *self)
{
    register struct Point1Obj *obj asm("r6") = self;
    struct ModelPoint l;
    struct PartObj *rec;
    s32 scale;
    s32 scaleVel;
    u32 *cursor;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *yPtr;
    s32 *zPtr;
    struct OamNode **oamSlot;
    s32 ptX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rotY;
    s32 tmp;
    s32 offX;

    cursor = obj->data;
    scale = *cursor++;
    scaleVel = *cursor++;
    rec = obj->rec;
    l.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.oam, blockFlags);
    yPtr = &l.y;
    zPtr = &l.z;
    oamSlot = &l.oam;
    for (i = 0; i < 2; i++)
    {
        ptX = *cursor++;
        l.x = ptX;
        l.y = *cursor++;
        l.z = *cursor++;
        scaledX = (ptX * scale) / 0x100;
        l.x = scaledX;
        scaledY = (l.y * scale) / 0x100;
        l.y = scaledY;
        scaledZ = (l.z * scale) / 0x100;
        l.z = scaledZ;
        tmp = scaledY;
        tmp = tmp * (gCosineTable[0] / 0x40);
        rotY = (tmp - (gSineTable[0] / 0x40) * scaledZ) / 0x100;
        l.y = rotY;
        l.z = ((scaledZ * (gCosineTable[0] / 0x40)) + ((gSineTable[0] / 0x40) * scaledY)) / 0x100;
        l.y = rotY - 0x400;

        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0)
            {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp - offX;
        }
        else
        {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0)
            {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp + offX;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera(&l.x, yPtr, zPtr, 0);
        oam_place_points(oamSlot, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved)
        {
            l.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = l.oam;
    }
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    cursor = obj->data;
    *cursor++ = scale;
    *cursor = scaleVel;
}

/* The copy of sprite_list_draw, spawned by spawn_sprite_list_draw_copy: draws a two-point sprite
 * object. data[0] is its scale (8.8 fixed point) and data[1] the scale's velocity. Each point is
 * scaled, rotated with the table entries at index 0, offset by the object's position and placed
 * through the camera. Then the scale grows by its velocity and the velocity decays by a quarter. */
void sprite_list_draw_copy(struct Point1Obj *self)
{
    register struct Point1Obj *obj asm("r6") = self;
    struct ModelPoint l;
    struct PartObj *rec;
    s32 scale;
    s32 scaleVel;
    u32 *cursor;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *yPtr;
    s32 *zPtr;
    struct OamNode **oamSlot;
    s32 ptX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rotY;
    s32 tmp;
    s32 offX;

    cursor = obj->data;
    scale = *cursor++;
    scaleVel = *cursor++;
    rec = obj->rec;
    l.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.oam, blockFlags);
    yPtr = &l.y;
    zPtr = &l.z;
    oamSlot = &l.oam;
    for (i = 0; i < 2; i++)
    {
        ptX = *cursor++;
        l.x = ptX;
        l.y = *cursor++;
        l.z = *cursor++;
        scaledX = (ptX * scale) / 0x100;
        l.x = scaledX;
        scaledY = (l.y * scale) / 0x100;
        l.y = scaledY;
        scaledZ = (l.z * scale) / 0x100;
        l.z = scaledZ;
        tmp = scaledY;
        tmp = tmp * (gCosineTable[0] / 0x40);
        rotY = (tmp - (gSineTable[0] / 0x40) * scaledZ) / 0x100;
        l.y = rotY;
        l.z = ((scaledZ * (gCosineTable[0] / 0x40)) + ((gSineTable[0] / 0x40) * scaledY)) / 0x100;
        l.y = rotY - 0x400;

        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0)
            {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp - offX;
        }
        else
        {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0)
            {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp + offX;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera(&l.x, yPtr, zPtr, 0);
        oam_place_points(oamSlot, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved)
        {
            l.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = l.oam;
    }
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    cursor = obj->data;
    *cursor++ = scale;
    *cursor = scaleVel;
}

/* Draws a two-point sprite object, the same as sprite_list_draw (this copy is spawned by
 * spawn_sprite_list_draw_copy). data[0] is its scale (8.8 fixed point) and data[1] the scale's
 * velocity. Each point is scaled, rotated with the table entries at index 0, offset by the object's
 * position and placed through the camera. Then the scale grows by its velocity and the velocity
 * decays by a quarter. */
void obj_zoom_grow2_3494(struct Point1Obj *self)
{
    register struct Point1Obj *obj asm("r6") = self;
    struct ModelPoint l;
    struct PartObj *rec;
    s32 scale;
    s32 scaleVel;
    u32 *cursor;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *yPtr;
    s32 *zPtr;
    struct OamNode **oamSlot;
    s32 ptX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rotY;
    s32 tmp;
    s32 offX;

    cursor = obj->data;
    scale = *cursor++;
    scaleVel = *cursor++;
    rec = obj->rec;
    l.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.oam, blockFlags);
    yPtr = &l.y;
    zPtr = &l.z;
    oamSlot = &l.oam;
    for (i = 0; i < 2; i++)
    {
        ptX = *cursor++;
        l.x = ptX;
        l.y = *cursor++;
        l.z = *cursor++;
        scaledX = (ptX * scale) / 0x100;
        l.x = scaledX;
        scaledY = (l.y * scale) / 0x100;
        l.y = scaledY;
        scaledZ = (l.z * scale) / 0x100;
        l.z = scaledZ;
        tmp = scaledY;
        tmp = tmp * (gCosineTable[0] / 0x40);
        rotY = (tmp - (gSineTable[0] / 0x40) * scaledZ) / 0x100;
        l.y = rotY;
        l.z = ((scaledZ * (gCosineTable[0] / 0x40)) + ((gSineTable[0] / 0x40) * scaledY)) / 0x100;
        l.y = rotY - 0x400;

        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0)
            {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp - offX;
        }
        else
        {
            tmp = obj->posX;
            offX = scaledX;
            if (offX < 0)
            {
                offX += 0xFF;
            }
            offX >>= 8;
            l.x = tmp + offX;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera(&l.x, yPtr, zPtr, 0);
        oam_place_points(oamSlot, blockFlags, l.x, l.y, l.z << 14, 0, 0);
        if (!modelSaved)
        {
            l.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
    }
    if (modelSaved)
    {
        gModelCtx->oamCur = l.oam;
    }
    scale += scaleVel;
    scaleVel = (scaleVel * 3) / 4;
    cursor = obj->data;
    *cursor++ = scale;
    *cursor = scaleVel;
}

/* Effect update: draws 2 pieces that spread out (scale grows by a speed that slows to 4/5 each frame),
   put through a zero-angle turn around the x axis and lifted 4 pixels; state is 2 words in obj->data
   (scale, scale speed). */
void obj_zoom_grow2_3678(struct Point1Obj *obj)
{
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
    s32 sy;
    s32 sz;
    s32 ry;
    s32 t;
    s32 pos;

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
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 2; piece++)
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
        /* turn by angle 0 around the x axis, then lift 4 pixels */
        t = sy;
        t = t * (gCosineTable[0] / 0x40);
        ry = (t - (gSineTable[0] / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (gCosineTable[0] / 0x40)) + ((gSineTable[0] / 0x40) * sy)) / 0x100;
        pt.y = ry - 0x400;

        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = sx;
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
            pos = sx;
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
    scaleSpeed = (scaleSpeed * 4) / 5;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set) and counts its age up, so the record's
 * 0x180 - age fields shrink every frame. State in obj->data: an untouched word,
 * the age, then the offset (x, y, z).
 */
void obj_point_shrink180_3858(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 keepWord;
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
    keepWord = *state++;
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
    *state++ = keepWord;
    *state = age;
}

/* Effect update: draws one sprite piece at the object's position plus an 8.8 fixed point offset (x mirrored
   when flag 0x80 is set) and shrinks the sprite from 1.5x by 1/256 per frame. obj->data holds a word that is
   kept as it is, the age, then the piece's offset (x, y, z). */
void obj_point_shrink180_3978(struct Point1Obj *obj)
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
    age++;
    rec->unk4 = 0x180 - age;
    rec->unk6 = 0x180 - age;
    state = obj->data;
    *state++ = keptWord;
    *state = age;
}

/*
 * Effect update: four sprites whose offsets (8.8 fixed point) are scaled by a
 * zoom that grows by a decaying velocity, rotated by a fixed yaw (angle 32)
 * and pitch (angle 64), then drawn around the object (mirrored in X when
 * flag 0x80 is set). The record's 0x180 - age fields shrink every frame.
 */
void obj_zoom_spin4_3a98(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 zoom;
    s32 zoomVel;
    u32 age;
    struct PartObj *rec;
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
    s32 yawZ;
    s32 yawX;
    s32 pitchY;
    s32 pitchZ;
    s32 tmp;
    s32 ofs;

    state = obj->data;
    zoom = *state++;
    zoomVel = *state++;
    age = *state++;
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
        tmp = scaledZ;
        tmp = tmp * (gCosineTable[32] / 0x40);
        yawZ = (tmp - (gSineTable[32] / 0x40) * scaledX) / 0x100;
        pt.z = yawZ;
        yawX = ((scaledX * (gCosineTable[32] / 0x40)) + ((gSineTable[32] / 0x40) * scaledZ)) / 0x100;
        pt.x = yawX;

        /* pitch: rotate in the Y/Z plane */
        tmp = scaledY;
        tmp = tmp * (gCosineTable[64] / 0x40);
        pitchY = (tmp - (gSineTable[64] / 0x40) * yawZ) / 0x100;
        pt.y = pitchY;
        pitchZ = ((yawZ * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * scaledY)) / 0x100;
        pt.z = pitchZ;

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
    zoomVel = (zoomVel * 3) / 4;
    age++;
    rec->unk4 = 0x180 - age;
    rec->unk6 = 0x180 - age;
    state = obj->data;
    *state++ = zoom;
    *state++ = zoomVel;
    *state = age;
}

/* Effect update: draws 2 pieces that spread out (scale grows by a speed that slows to 3/4 each frame),
   put through the x-axis rotation with angle 0 (no tilt); state is 2 words in obj->data (scale,
   scale speed), followed by each piece's offset (x, y, z). */
void obj_zoom_grow2_3d00(struct Point1Obj *obj)
{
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
    s32 sy;
    s32 sz;
    s32 ry;
    s32 t;
    s32 pos;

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
    for (piece = 0; piece < 2; piece++)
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
        /* rotate around the x axis by angle 0 */
        t = sy;
        t = t * (gCosineTable[0] / 0x40);
        ry = (t - (gSineTable[0] / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (gCosineTable[0] / 0x40)) + ((gSineTable[0] / 0x40) * sy)) / 0x100;

        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = sx;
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
            pos = sx;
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
    scaleSpeed = (scaleSpeed * 3) / 4;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 fixed point offset
   (x mirrored when flag 0x80 is set), with no scaling. obj->data holds a word that is written back
   unchanged, then the piece's offset (x, y, z). */
void obj_point_fixed_3ed8(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 first;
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
    first = *state++;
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
    state = obj->data;
    *state = first;
}

// Places the one point in the object's data (an 8.8 offset after a header word, mirrored when the
// object is flipped) at the object's position, through the camera. The header word is written back
// unchanged.
void obj_point_fixed_3fd8(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    u32 header;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 base;
    s32 offs;

    data = obj->data;
    header = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base - offs;
        }
        else
        {
            base = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base + offs;
        }
        base = obj->posY;
        offs = pt.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.y = base + offs;
        base = obj->posZ;
        offs = pt.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.z = base + offs;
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
    data = obj->data;
    *data = header;
}

// Same as obj_point_fixed_3fd8: places the one point in the object's data (an 8.8 offset after a
// header word, mirrored when the object is flipped) at the object's position, through the camera.
// The header word is written back unchanged.
void obj_point_fixed_40d8(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    u32 header;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 base;
    s32 offs;

    data = obj->data;
    header = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base - offs;
        }
        else
        {
            base = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base + offs;
        }
        base = obj->posY;
        offs = pt.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.y = base + offs;
        base = obj->posZ;
        offs = pt.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.z = base + offs;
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
    data = obj->data;
    *data = header;
}

// Places the one point in the object's data (an 8.8 offset after a header word, mirrored when the
// object is flipped) at the object's position, through the camera. The header word is written back
// unchanged. Same code as obj_point_fixed_3fd8.
void obj_point_fixed_41d8(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    u32 header;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 base;
    s32 offs;

    data = obj->data;
    header = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base - offs;
        }
        else
        {
            base = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base + offs;
        }
        base = obj->posY;
        offs = pt.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.y = base + offs;
        base = obj->posZ;
        offs = pt.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.z = base + offs;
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
    data = obj->data;
    *data = header;
}

/* Effect update: draws 5 pieces that spread out (scale grows by a speed that slows to 3/4 each frame),
   tilted by 42/256 of a turn around the x axis and lifted 4 pixels; state is 2 words in obj->data
   (scale, scale speed), followed by each piece's offset (x, y, z). */
void obj_zoom_tilt5_42d8(struct Point1Obj *obj)
{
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
    s32 sy;
    s32 sz;
    s32 ry;
    s32 t;
    s32 pos;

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
    for (piece = 0; piece < 5; piece++)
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
        /* tilt by 42/256 of a turn around the x axis */
        t = sy;
        t = t * (gCosineTable[42] / 0x40);
        ry = (t - (gSineTable[42] / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (gCosineTable[42] / 0x40)) + ((gSineTable[42] / 0x40) * sy)) / 0x100;
        /* 4 pixels up */
        pt.y = ry - 0x400;

        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            t = obj->posX;
            pos = sx;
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
            pos = sx;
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
    scaleSpeed = (scaleSpeed * 3) / 4;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

void obj_zoom_spin5_44b8(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 rise;
    s32 frames;
    s32 spinAngle;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *state;
    s32 pieceX;
    s32 pieceY;
    s32 pieceZ;
    s32 scaledY;
    s32 scaledZ;
    s32 tiltZ;
    s32 turnX;
    s32 spinX;
    s32 cur;
    s32 tmp;
    s32 dx;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    rise = *state++;
    frames = *state++;
    spinAngle = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (piece = 0; piece < 5; piece++)
    {
        pieceX = *state++;
        pt.x = pieceX;
        pieceY = *state++;
        pt.y = pieceY;
        pieceZ = *state++;
        pt.z = pieceZ;
        pt.x = (pieceX * scale) / 0x100;
        scaledY = (pieceY * scale) / 0x100;
        pt.y = scaledY;
        scaledZ = (pieceZ * scale) / 0x100;
        pt.z = scaledZ;
        /* tilt around the x axis (table angle 48) */
        tmp = scaledY;
        tmp = tmp * (gCosineTable[48] / 0x40);
        pt.y = (tmp - (gSineTable[48] / 0x40) * scaledZ) / 0x100;
        tiltZ = (scaledZ * (gCosineTable[48] / 0x40) + (gSineTable[48] / 0x40) * scaledY) / 0x100;
        pt.z = tiltZ;
        /* turn around the y axis (table angle 82) */
        cur = tiltZ;
        pt.z = (cur * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * pt.x) / 0x100;
        cur = pt.x;
        turnX = (cur * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * tiltZ) / 0x100;
        pt.x = turnX;
        /* spin around the z axis */
        spinX = turnX;
        spinX = spinX * (gCosineTable[spinAngle & 0xFF] / 0x40);
        spinX = (spinX - (gSineTable[spinAngle & 0xFF] / 0x40) * pt.y) / 0x100;
        pt.x = spinX;
        cur = pt.y;
        pt.y =
            (cur * (gCosineTable[spinAngle & 0xFF] / 0x40) + (gSineTable[spinAngle & 0xFF] / 0x40) * turnX) /
            0x100;

        /* bit 7: mirrored, so the piece's x offset is subtracted */
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            dx = spinX;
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
            dx = spinX;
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
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 4) / 5;
    rise += frames;
    frames++;
    spinAngle += 6;
    /* the sprite's height and its scale (0x100 down to 0x100 - rise) follow rise */
    rec->unkC = ((obj->flags & 0x80) ? -rise : rise) / 8 << 8;
    rec->unk4 = 0x100 - rise;
    rec->unk6 = 0x100 - rise;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state++ = rise;
    *state++ = frames;
    *state = spinAngle;
}

/* Effect update: draws 5 pieces that grow (scale grows by scaleSpeed, which drops to 4/5 each frame),
   tilt around the x axis, turn around the y axis and spin around the z axis (spinAngle, +6 a frame).
   Then the sprite lifts and shrinks with rise (rise and frames count up each frame).
   State in obj->data: 5 header words (scale, scaleSpeed, rise, frames, spinAngle), then x, y, z per piece. */
void obj_zoom_spin5_4794(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 rise;
    s32 frames;
    s32 spinAngle;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *state;
    s32 pieceX;
    s32 pieceY;
    s32 pieceZ;
    s32 scaledY;
    s32 scaledZ;
    s32 tiltZ;
    s32 turnX;
    s32 spinX;
    s32 cur;
    s32 tmp;
    s32 dx;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    rise = *state++;
    frames = *state++;
    spinAngle = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (piece = 0; piece < 5; piece++)
    {
        pieceX = *state++;
        pt.x = pieceX;
        pieceY = *state++;
        pt.y = pieceY;
        pieceZ = *state++;
        pt.z = pieceZ;
        pt.x = (pieceX * scale) / 0x100;
        scaledY = (pieceY * scale) / 0x100;
        pt.y = scaledY;
        scaledZ = (pieceZ * scale) / 0x100;
        pt.z = scaledZ;
        /* tilt around the x axis (table angle 48) */
        tmp = scaledY;
        tmp = tmp * (gCosineTable[48] / 0x40);
        pt.y = (tmp - (gSineTable[48] / 0x40) * scaledZ) / 0x100;
        tiltZ = (scaledZ * (gCosineTable[48] / 0x40) + (gSineTable[48] / 0x40) * scaledY) / 0x100;
        pt.z = tiltZ;
        /* turn around the y axis (table angle 82) */
        cur = tiltZ;
        pt.z = (cur * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * pt.x) / 0x100;
        cur = pt.x;
        turnX = (cur * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * tiltZ) / 0x100;
        pt.x = turnX;
        /* spin around the z axis */
        spinX = turnX;
        spinX = spinX * (gCosineTable[spinAngle & 0xFF] / 0x40);
        spinX = (spinX - (gSineTable[spinAngle & 0xFF] / 0x40) * pt.y) / 0x100;
        pt.x = spinX;
        cur = pt.y;
        pt.y =
            (cur * (gCosineTable[spinAngle & 0xFF] / 0x40) + (gSineTable[spinAngle & 0xFF] / 0x40) * turnX) /
            0x100;

        /* bit 7: mirrored, so the piece's x offset is subtracted */
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            dx = spinX;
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
            dx = spinX;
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
    scale += scaleSpeed;
    scaleSpeed = (scaleSpeed * 4) / 5;
    rise += frames;
    frames++;
    spinAngle += 6;
    /* the sprite's height and its scale (0x180 down to 0x180 - rise) follow rise */
    rec->unkC = ((obj->flags & 0x80) ? -rise : rise) / 8 << 8;
    rec->unk4 = 0x180 - rise;
    rec->unk6 = 0x180 - rise;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state++ = rise;
    *state++ = frames;
    *state = spinAngle;
}

/* Effect update: draws 6 pieces that spread out (scale grows by scaleSpeed, which slows to 5/6 each
 * frame). Each piece is tipped by 48/256 of a turn around the x axis, turned by 82/256 around the y
 * axis and spun by spin around the z axis, then drawn at the object's position (mirrored when flags
 * bit 7 is set). The record's sprite angle and scale follow progress, which speeds up each frame.
 * State is 5 words in obj->data (scale, scaleSpeed, progress, progressStep, spin), then each piece's
 * offset (x, y, z). */
void obj_zoom_spin6_4a70(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 progress;
    s32 progressStep;
    s32 spin;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *state;
    s32 offX;
    s32 offY;
    s32 offZ;
    s32 scaledY;
    s32 scaledZ;
    s32 tippedZ;
    s32 turnedX;
    s32 spunX;
    s32 work;
    s32 tmp;
    s32 pixX;

    state = obj->data;
    scale = *state++;
    scaleSpeed = *state++;
    progress = *state++;
    progressStep = *state++;
    spin = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (piece = 0; piece < 6; piece++)
    {
        offX = *state++;
        pt.x = offX;
        offY = *state++;
        pt.y = offY;
        offZ = *state++;
        pt.z = offZ;
        pt.x = (offX * scale) / 0x100;
        scaledY = (offY * scale) / 0x100;
        pt.y = scaledY;
        scaledZ = (offZ * scale) / 0x100;
        pt.z = scaledZ;
        /* tilt around the x axis */
        tmp = scaledY;
        tmp = tmp * (gCosineTable[48] / 0x40);
        pt.y = (tmp - (gSineTable[48] / 0x40) * scaledZ) / 0x100;
        tippedZ = (scaledZ * (gCosineTable[48] / 0x40) + (gSineTable[48] / 0x40) * scaledY) / 0x100;
        pt.z = tippedZ;
        /* turn around the y axis */
        work = tippedZ;
        pt.z = (work * (gCosineTable[82] / 0x40) - (gSineTable[82] / 0x40) * pt.x) / 0x100;
        work = pt.x;
        turnedX = (work * (gCosineTable[82] / 0x40) + (gSineTable[82] / 0x40) * tippedZ) / 0x100;
        pt.x = turnedX;
        /* spin around the z axis */
        spunX = turnedX;
        spunX = spunX * (gCosineTable[spin & 0xFF] / 0x40);
        spunX = (spunX - (gSineTable[spin & 0xFF] / 0x40) * pt.y) / 0x100;
        pt.x = spunX;
        work = pt.y;
        pt.y =
            (work * (gCosineTable[spin & 0xFF] / 0x40) + (gSineTable[spin & 0xFF] / 0x40) * turnedX) / 0x100;

        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            pixX = spunX;
            if (pixX < 0)
            {
                pixX += 0xFF;
            }
            pixX >>= 8;
            pt.x = tmp - pixX;
        }
        else
        {
            tmp = obj->posX;
            pixX = spunX;
            if (pixX < 0)
            {
                pixX += 0xFF;
            }
            pixX >>= 8;
            pt.x = tmp + pixX;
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
    scaleSpeed = (scaleSpeed * 5) / 6;
    progress += progressStep;
    progressStep++;
    spin += 6;
    rec->unkC = ((obj->flags & 0x80) ? -progress : progress) / 8 << 8;
    rec->unk4 = 0x200 - progress;
    rec->unk6 = 0x200 - progress;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state++ = progress;
    *state++ = progressStep;
    *state = spin;
}

/* Effect update: draws one sprite piece at the object's position plus an 8.8 fixed point offset (x mirrored
   when flag 0x80 is set) and shrinks the sprite from normal size by 1/256 per frame. obj->data holds the
   age, then the piece's offset (x, y, z). */
void obj_point_shrink_4d4c(struct Point1Obj *obj)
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
    rec->unk4 = 0x100 - age;
    rec->unk6 = 0x100 - age;
    state = obj->data;
    *state = age;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// flag 0x80 is set) and shrinks the sprite by one more 1/256 step each frame (scale 0x100 - frames).
// State in obj->data: the frame count, then the piece's x, y, z.
void obj_point_shrink_4e60(struct Point1Obj *obj)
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

#define OBJ_FLAG_FLIP_X 0x80 /* the piece offsets are mirrored in x */
#define TILT_ANGLE 16       /* the tilt around the x axis, in 1/256 turns */
#define TURN_ANGLE 48       /* the turn around the z axis, in 1/256 turns */

/* Effect update: draws one sprite piece at the object's position plus an 8.8 fixed point offset (x mirrored
   when flag 0x80 is set) and shrinks the sprite from 1.5x by 1/256 per frame. obj->data holds the age,
   then the piece's offset (x, y, z). */
void obj_point_shrink180_4f74(struct Point1Obj *obj)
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

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// flag 0x80 is set) and shrinks the sprite from 1.5x by one more 1/256 step each frame (scale
// 0x180 - frames). State in obj->data: the frame count, then the piece's x, y, z.
void obj_point_shrink180_5088(struct Point1Obj *obj)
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
    rec->unk4 = 0x180 - frames;
    rec->unk6 = 0x180 - frames;
    state = obj->data;
    *state = frames;
}

/*
 * Draws 1 sprite. obj->data holds a frame count, then one x/y/z point (8.8 fixed) that is mirrored
 * when the object is flipped, offset by the object's position and placed on screen through the
 * camera. Each frame the count goes up and the record's x and y scale (unk4/unk6) are set to
 * 0x200 - count, so the sprite shrinks from twice its size.
 */
void obj_point_shrink200_519c(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    u32 frame;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 base;
    s32 offs;

    data = obj->data;
    frame = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base - offs;
        }
        else
        {
            base = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base + offs;
        }
        base = obj->posY;
        offs = pt.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.y = base + offs;
        base = obj->posZ;
        offs = pt.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.z = base + offs;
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
    frame++;
    rec->unk4 = 0x200 - frame;
    rec->unk6 = 0x200 - frame;
    data = obj->data;
    *data = frame;
}

/* Effect update: draws one sprite piece at the object's position plus an 8.8 fixed point offset (x mirrored
   when flag 0x80 is set) and shrinks the sprite from 2x by 1/256 per frame. obj->data holds the age,
   then the piece's offset (x, y, z). */
void obj_point_shrink200_52b0(struct Point1Obj *obj)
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
    rec->unk4 = 0x200 - age;
    rec->unk6 = 0x200 - age;
    state = obj->data;
    *state = age;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored
   when flag 0x80 is set), at a fixed size. obj->data holds the piece's offset (x, y, z). */
void obj_point_fixed_53c4(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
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
}

/*
 * Draws 1 sprite. obj->data holds a frame count, then one x/y/z point (8.8 fixed) that is mirrored
 * when the object is flipped, offset by the object's position and placed on screen through the
 * camera. Each frame the count goes up and the record's unk4/unk6 (x/y size) are set to
 * 0x180 - count and 0x100 - count, so the sprite shrinks from a wide start.
 */
void obj_point_shrink_wide_54b8(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    u32 frame;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 base;
    s32 offs;

    data = obj->data;
    frame = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base - offs;
        }
        else
        {
            base = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base + offs;
        }
        base = obj->posY;
        offs = pt.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.y = base + offs;
        base = obj->posZ;
        offs = pt.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.z = base + offs;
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
    frame++;
    rec->unk4 = 0x180 - frame;
    rec->unk6 = 0x100 - frame;
    data = obj->data;
    *data = frame;
}

// Effect update: four sprite pieces spin about the vertical axis, tilt and turn in 3D, and are drawn
// around the object's position (mirrored in x with OBJ_FLAG_FLIP_X). The whole effect zooms out: its
// scale and shrink step grow each frame and its angle keeps spinning. obj->data holds, in order,
// scale, scaleSpeed, shrink, shrinkSpeed and spin, then the four pieces' offsets (x, y, z).
void obj_zoom_spin4_55d0(struct Point1Obj *obj)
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
    for (piece = 0; piece < 4; piece++)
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
    rec->unk4 = 0x140 - shrink;
    rec->unk6 = 0x140 - shrink;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleSpeed;
    *data++ = shrink;
    *data++ = shrinkSpeed;
    *data = spin;
}

/*
 * Draws 6 sprites that zoom out and spin. obj->data holds a scale, its growth per frame and a turn
 * angle (256 to a turn), then 6 x/y/z points. Each point is scaled by scale/256, turned about the
 * vertical axis, tilted by 12/256 of a turn, mirrored when the object is flipped, offset by the
 * object's position and placed on screen through the camera. Each frame the scale grows by its
 * growth, which shrinks to 3/4, and the angle advances by 3.
 */
void obj_zoom_tilt6_58c0(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleVel;
    s32 angle;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    u32 *data;
    s16 *cosTable;
    s16 *sinTable;
    s16 *cosEntry;
    s16 *sinEntry;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rz;
    s32 rx;
    s32 ty;
    s32 tz;
    s32 tmp;
    s32 offs;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    angle = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    pieceCount = block_flag_byte(rec);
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

        /* turn about the vertical axis */
        rz = sz;
        cosTable = gCosineTable;
        cosEntry = cosTable + (angle & 0xFF);
        rz = rz * (*cosEntry / 0x40);
        sinTable = gSineTable;
        sinEntry = sinTable + (angle & 0xFF);
        rz = (rz - (*sinEntry / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosEntry / 0x40) + (*sinEntry / 0x40) * sz) / 0x100;
        pt.x = rx;

        /* fixed tilt towards the camera */
        tmp = sy;
        tmp = tmp * (cosTable[12] / 0x40);
        ty = (tmp - (sinTable[12] / 0x40) * rz) / 0x100;
        pt.y = ty;
        tz = (rz * (cosTable[12] / 0x40) + ((sinTable[12] / 0x40) * sy)) / 0x100;
        pt.z = tz;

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
    angle += 3;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = angle;
}
