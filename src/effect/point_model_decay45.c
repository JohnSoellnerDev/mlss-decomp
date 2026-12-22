/* Decaying and summed point effects, with the spawn table for the point-1 effects. */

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
#include "effect/particle_points.h"
#include "effect/point_model_decay45.h"
#include "effect/point_model_rem_step.h"
#include "effect/point_model_sum_rem.h"
#include "effect/point_model_tilt45.h"
#include "effect/point_model_turn_rem6.h"
#include "effect/point_model_turn_step.h"
#include "globals.h"

/*
 * Draws the object's point: it sits at its position plus the offset from its data (x mirrored when flags bit 7 is
 * set), and the zoom grows by zoomStep. zoomStep shrinks to 2/3 each frame, so the zoom eases out.
 */
void obj_point1_zoom23_acc_5cd0(struct Point1Obj *obj)
{
    struct ModelPoint point;
    u32 *data;
    s32 zoomStep;
    s32 zoom;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *pz;
    struct OamNode **pmodel;
    s32 *py;
    s32 offsetX;
    s32 base;
    s32 offset;

    data = obj->data;
    zoomStep = *(data++);
    zoom = *(data++);
    rec = obj->rec;
    point.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(point.oam, blockFlags);
    py = &point.y;
    pz = &point.z;
    pmodel = &point.oam;
    for (i = 0; i < 1; i++)
    {
        offsetX = *(data++);
        point.x = offsetX;
        point.y = *(data++);
        point.z = *(data++);
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            point.x = base - offset;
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
            point.x = base + offset;
        }
        base = obj->posY;
        offset = point.y;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        point.y = base + offset;
        base = obj->posZ;
        offset = point.z;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        point.z = base + offset;
        offset_words_camera(&point.x, py, pz, 0);
        oam_place_points(pmodel, blockFlags, point.x, point.y, point.z << 14, 0, 0);
        if (!(modelSaved & 0xFF))
        {
            point.oam = gModelCtx->oamCur;
            modelSaved = 1;
        }
    }

    if (modelSaved)
    {
        gModelCtx->oamCur = point.oam;
    }
    zoom += zoomStep;
    zoomStep = (zoomStep * 2) / 3;
    rec->unk4 = zoom;
    rec->unk6 = zoom / 3;
    data = obj->data;
    *(data++) = zoomStep;
    *data = zoom;
}

/*
 * Effect update: draws 1 piece at its offset from obj->data (mirrored in x if obj->flags bit 7 is
 * set) and grows the sprite: the scale rises by its speed every frame and the speed drops to 4/5.
 * obj->data: scale speed, scale (8.8), then the piece's x, y, z (8.8).
 */
void obj_point1_decay45_5e00(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    s32 scaleSpeed;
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
    scaleSpeed = *state++;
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

        /* flags bit 7: mirrored in x */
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
    scale += scaleSpeed;
    scaleSpeed = scaleSpeed * 4 / 5;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state++ = scaleSpeed;
    *state = scale;
}

/* Effect update: draws one piece at its offset from the object (mirrored when flags bit 7 is set)
   while its sprite grows by a speed that slows to 6/7 each frame; state is 2 words in obj->data
   (grow speed, sprite scale), followed by the piece's offset (x, y, z). */
void obj_point1_decay67_5f1c(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    s32 growSpeed;
    u32 spriteScale;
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
    growSpeed = *state++;
    spriteScale = *state++;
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
    spriteScale += growSpeed;
    growSpeed = growSpeed * 6 / 7;
    rec->unk4 = spriteScale;
    rec->unk6 = spriteScale;
    state = obj->data;
    *state++ = growSpeed;
    *state = spriteScale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and grows (or shrinks) the sprite's scale by a constant step each frame.
   obj->data holds the step, the current scale, then the piece's offset (x, y, z). */
void obj_point1_sum_6040(struct Point1Obj *obj)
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

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set) and grows its scale by a constant speed
 * every frame. State in obj->data: the scale speed, the scale, then the offset (x, y, z).
 */
void obj_point1_sum_6150(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    u32 scaleSpeed;
    u32 scale;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offsetX;
    s32 pos;
    s32 offset;

    data = obj->data;
    scaleSpeed = *data++;
    scale = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, blockFlags);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos - offset;
        }
        else
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos + offset;
        }
        pos = obj->posY;
        offset = pt.y;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = pos + offset;
        pos = obj->posZ;
        offset = pt.z;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = pos + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, blockFlags, pt.x, pt.y, pt.z << 14, 0, 0);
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
    rec->unk4 = scale;
    rec->unk6 = scale;
    data = obj->data;
    *data++ = scaleSpeed;
    *data = scale;
}

/*
 * Draws the object's one point (an offset in 1/256 pixels from its position, mirrored when
 * flags bit 7 flips it), then grows it: data[1] (the scale) gains data[0] (the constant growth
 * rate). The record's x scale gets the new scale, its y scale a third.
 */
void obj_point1_div3_6260(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    u32 growth;
    s32 scale;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offsetX;
    s32 pos;
    s32 offset;

    data = obj->data;
    growth = *data++;
    scale = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, blockFlags);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos - offset;
        }
        else
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos + offset;
        }
        pos = obj->posY;
        offset = pt.y;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = pos + offset;
        pos = obj->posZ;
        offset = pt.z;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = pos + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, blockFlags, pt.x, pt.y, pt.z << 14, 0, 0);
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
    scale += growth;
    rec->unk4 = scale;
    rec->unk6 = scale / 3;
    data = obj->data;
    *data++ = growth;
    *data = scale;
}

/*
 * Draws the object's one point (an offset in 1/256 pixels from its position, mirrored when
 * flags bit 7 flips it), then grows it: data[1] (the scale) gains data[0] (the growth rate)
 * each frame. The record's x scale gets the new scale, its y scale half of it.
 */
void obj_point1_half_637c(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    u32 growth;
    s32 scale;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offsetX;
    s32 pos;
    s32 offset;

    data = obj->data;
    growth = *data++;
    scale = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, blockFlags);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos - offset;
        }
        else
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos + offset;
        }
        pos = obj->posY;
        offset = pt.y;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = pos + offset;
        pos = obj->posZ;
        offset = pt.z;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = pos + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, blockFlags, pt.x, pt.y, pt.z << 14, 0, 0);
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
    scale += growth;
    rec->unk4 = scale;
    rec->unk6 = scale / 2;
    data = obj->data;
    *data++ = growth;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and grows (or shrinks) the sprite's scale by a constant step each frame.
   obj->data holds the step, the current scale, then the piece's offset (x, y, z). */
void obj_point1_sum_6494(struct Point1Obj *obj)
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
   obj->data holds the step, the current scale, then the piece's offset (x, y, z). */
void obj_point1_sum_65a4(struct Point1Obj *obj)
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

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set) and changes its scale by a fixed step
 * every frame. State in obj->data: the scale step, the scale, then the offset
 * (x, y, z).
 */
void obj_point1_sum_66b4(struct Point1Obj *obj)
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

/*
 * Effect update: draws 1 piece at its fixed offset while the record's sprite scales up and spins:
 * the scale (x and y alike) grows by the zoom speed and the angle turns by 2/256 every frame
 * (the other way when flags bit 7 mirrors it). State is 3 words in obj->data (zoom speed, scale,
 * angle), then 3 words (x, y, z) for the piece.
 */
void obj_point1_turn_p2_67c4(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 zoomVel;
    u32 scale;
    s32 angle;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 pieceX;
    s32 base;
    s32 ofs;

    state = obj->data;
    zoomVel = *state++;
    scale = *state++;
    angle = *state++;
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
        pieceX = *state++;
        pt.x = pieceX;
        pt.y = *state++;
        pt.z = *state++;
        /* flags bit 7: mirrored in x */
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            ofs = pieceX;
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
            ofs = pieceX;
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
    scale += zoomVel;
    angle += 2;
    rec->unk4 = scale;
    rec->unk6 = scale;
    if (obj->flags & 0x80)
    {
        rec->unkC = (-angle) << 8;
    }
    else
    {
        rec->unkC = angle << 8;
    }
    state = obj->data;
    *state++ = zoomVel;
    *state++ = scale;
    *state = angle;
}

/*
 * Effect update for one point that grows and spins: each frame the sprite's x/y scale (8.8) grows
 * by the scale speed and its angle turns by -4/256 of a turn (the other way when flags bit 7 is set).
 * State in obj->data: scale speed, scale, angle, then the point's offset (x, y, z).
 */
void obj_point1_turn_m4_6900(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 scaleSpeed;
    u32 scale;
    s32 angle;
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
    scaleSpeed = *state++;
    scale = *state++;
    angle = *state++;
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
        /* flags bit 7: mirrored in x */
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
    scale += scaleSpeed;
    angle += -4;
    rec->unk4 = scale;
    rec->unk6 = scale;
    if (obj->flags & 0x80)
    {
        rec->unkC = (-angle) << 8;
    }
    else
    {
        rec->unkC = angle << 8;
    }
    state = obj->data;
    *state++ = scaleSpeed;
    *state++ = scale;
    *state = angle;
}

/*
 * Draws a growing burst of 8 sprites. obj->data holds the burst's scale, scale velocity and
 * angle, then 8 x/y/z points. Each point is scaled by scale/256, rotated about the vertical
 * axis by the angle, tilted by a fixed angle (12/256 of a turn), mirrored when the object is
 * flipped, offset by the object's position and placed on screen through the camera.
 * Afterwards the burst grows by its velocity (which decays by 7/8); the angle stays the same.
 */
void obj_zoom_model8_turn_6a40(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleVel;
    s32 angle;
    struct PartObj *rec;
    u32 *data;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s16 *cosEntry;
    s16 *sinEntry;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rz;
    s32 rx;
    s32 ry;
    s32 tiltZ;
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
    for (i = 0; i < 8; i++)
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

        /* rotate about the vertical axis */
        ry = sz;
        cosEntry = &gCosineTable[angle & 0xFF];
        ry = ry * (*cosEntry / 0x40);
        sinEntry = &gSineTable[angle & 0xFF];
        rz = (ry - (*sinEntry / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosEntry / 0x40) + (*sinEntry / 0x40) * sz) / 0x100;
        pt.x = rx;

        /* fixed tilt towards the camera */
        tmp = sy;
        tmp = tmp * (gCosineTable[12] / 0x40);
        ry = (tmp - (gSineTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        tiltZ = ((rz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * sy)) / 0x100;
        pt.z = tiltZ;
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
    scaleVel = (scaleVel * 7) / 8;
    rec->unk4 = 0x104;
    rec->unk6 = 0x104;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = angle;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   turned by a fixed yaw, tilted by a fixed angle (12/256) and drawn 8 px higher; the record's size
   is set to 0x104. State is 3 words in obj->data (scale, scale speed, yaw). */
void obj_zoom_model8_turn_6cbc(struct Point1Obj *obj)
{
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
    s16 *cosp;
    s16 *sinp;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rz;
    s32 rx;
    s32 ry;
    s32 tz;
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
        /* turn around the vertical axis */
        ry = sz;
        cosp = &gCosineTable[yaw & 0xFF];
        ry = ry * (*cosp / 0x40);
        sinp = &gSineTable[yaw & 0xFF];
        rz = (ry - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        t = t * (gCosineTable[12] / 0x40);
        ry = (t - (gSineTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        tz = ((rz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * sy)) / 0x100;
        pt.z = tz;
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
    rec->unk4 = 0x104;
    rec->unk6 = 0x104;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state = yaw;
}

/* Pulse at 4 model points: each frame the zoom grows by its step and the step decays to 7/8.
   The points are scaled, turned a quarter turn about the vertical axis, tilted by a fixed angle
   (table index 12), lifted 8 pixels and placed; the sprite's scale is fixed at 0xF0. */
void obj_pulse_tilt_model4(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 zoom;
    s32 step;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **oamCursor;
    u32 *words;
    s32 pointX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rotZ;
    s32 rotX;
    s32 rotY;
    s32 tiltZ;
    s32 tmp;
    s32 offset;

    words = obj->data;
    zoom = *(words++);
    step = *(words++);
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    oamCursor = &pt.oam;
    for (i = 0; i < 4; i++)
    {
        pointX = *(words++);
        pt.x = pointX;
        pt.y = *(words++);
        pt.z = *(words++);
        scaledX = (pointX * zoom) / 0x100;
        pt.x = scaledX;
        scaledY = (pt.y * zoom) / 0x100;
        pt.y = scaledY;
        scaledZ = pt.z;
        scaledZ = (scaledZ * zoom) / 0x100;
        pt.z = scaledZ;
        tmp = scaledZ;
        tmp = tmp * (gCosineTable[64] / 0x40);
        rotZ = (tmp - ((gSineTable[64] / 0x40) * scaledX)) / 0x100;
        pt.z = rotZ;
        rotX = ((scaledX * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * scaledZ)) / 0x100;
        pt.x = rotX;
        tmp = scaledY;
        tmp = tmp * (gCosineTable[12] / 0x40);
        rotY = (tmp - ((gSineTable[12] / 0x40) * rotZ)) / 0x100;
        pt.y = rotY;
        tiltZ = ((rotZ * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * scaledY)) / 0x100;
        pt.z = tiltZ;
        pt.y = rotY - 0x800;
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offset = rotX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = tmp - offset;
        }
        else
        {
            tmp = obj->posX;
            offset = rotX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = tmp + offset;
        }
        pt.y = obj->posY + (pt.y / 0x100);
        pt.z = obj->posZ + (pt.z / 0x100);
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(oamCursor, attr, pt.x, pt.y, pt.z << 14, 0, 0);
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
    zoom += step;
    step = (step * 7) / 8;
    rec->unk4 = 0xF0;
    rec->unk6 = 0xF0;
    words = obj->data;
    *(words++) = zoom;
    *words = step;
}

// Spawns an effect object: the first three values are the position, the fourth is the kind;
// the rest goes on the stack.

extern u8 gSpawnStartPoint1Diff7a90[];

/* Point1Obj.flags: the object faces left, so x offsets and angles are mirrored. */
#define POINT1_OBJ_MIRRORED 0x80

extern u8 gPoint1PhaseDecayParams08506e00[];
extern u8 gPoint1PhaseParams08506d54[];
extern u8 gPoint1PhaseParams08506d5c[];
extern u8 gPoint1PhaseParams08506d88[];
extern u8 gPoint1PhaseParams08506d90[];
extern u8 gPoint1PhaseParams08506d98[];
extern u8 gPoint1PhaseParams08506da0[];
extern u8 gPoint1PhaseParams08506dc0[];
extern u8 gPoint1PhaseParams08506dc8[];
extern u8 gPoint1PhaseParams08506dd0[];
extern u8 gPoint1PhaseParams08506dd8[];
extern u8 gPoint1PhaseParams08506de0[];
extern u8 gPoint1PhaseParams08506de8[];
extern u8 gPoint1PhaseParams08506df0[];
extern u8 gPoint1ValueStepParams08506e08[];
extern u8 gPoint1ZoomStep35Params08506d08[];
extern u8 gSpawnStartPoint1Decay312f58[];
extern u8 gSpawnStartPoint1Decay313064[];
extern u8 gSpawnStartPoint1Decay455e00[];
extern u8 gSpawnStartPoint1Decay675f1c[];
extern u8 gSpawnStartPoint1Div36260[];
extern u8 gSpawnStartPoint1Half637c[];
extern u8 gSpawnStartPoint1Half73c8[];
extern u8 gSpawnStartPoint1Mp2072b0[];
extern u8 gSpawnStartPoint1Pm207198[];
extern u8 gSpawnStartPoint1RemStep151738[];
extern u8 gSpawnStartPoint1RemStep212058[];
extern u8 gSpawnStartPoint1RemStep271f34[];
extern u8 gSpawnStartPoint1RemStep311618[];
extern u8 gSpawnStartPoint1Sum6040[];
extern u8 gSpawnStartPoint1Sum6150[];
extern u8 gSpawnStartPoint1Sum6494[];
extern u8 gSpawnStartPoint1Sum65a4[];
extern u8 gSpawnStartPoint1Sum66b4[];
extern u8 gSpawnStartPoint1SumA7760[];
extern u8 gSpawnStartPoint1SumB7870[];
extern u8 gSpawnStartPoint1SumC7980[];
extern u8 gSpawnStartPoint1TurnA74e0[];
extern u8 gSpawnStartPoint1TurnB7620[];
extern u8 gSpawnStartPoint1TurnM46900[];
extern u8 gSpawnStartPoint1TurnP267c4[];
extern u8 gSpawnStartPoint1ZoomStep152734[];
extern u8 gSpawnStartPoint1ZoomStep15Fab4[];
extern u8 gSpawnStartPoint1ZoomStep31005c[];
extern u8 gSpawnStartPoint1ZoomStep312614[];
extern u8 gSpawnStartPoint1ZoomStep31Ead4[];
extern u8 gSpawnStartPoint1ZoomStep31F994[];
extern u8 gSpawnStartPoint1ZoomStepHalf3170[];
extern u8 gSpawnStartPulseTiltModel46f38[];
extern u8 gSpawnStartPulseTiltTurn42cdc[];
extern u8 gSpawnStartSpinModel4Minus3217c[];
extern u8 gSpawnStartSpinModel4Plus323c8[];
extern u8 gSpawnStartZoomModel2Flat0624[];
extern u8 gSpawnStartZoomModel2FlatEe48[];
extern u8 gSpawnStartZoomModel2TurnRem6017c[];
extern u8 gSpawnStartZoomModel2TurnRem603d0[];
extern u8 gSpawnStartZoomModel3TurnRem60858[];
extern u8 gSpawnStartZoomModel3TurnRem60aac[];
extern u8 gSpawnStartZoomModel4Turn450d00[];
extern u8 gSpawnStartZoomModel4Turn45F2d0[];
extern u8 gSpawnStartZoomModel4TurnRem60f3c[];
extern u8 gSpawnStartZoomModel4TurnRem61190[];
extern u8 gSpawnStartZoomModel4TurnRem61858[];
extern u8 gSpawnStartZoomModel4TurnRem61aac[];
extern u8 gSpawnStartZoomModel5TurnRem6Ebf4[];
extern u8 gSpawnStartZoomModel6Flat13e4[];
extern u8 gSpawnStartZoomModel6FlatF760[];
extern u8 gSpawnStartZoomModel6TurnRem6F07c[];
extern u8 gSpawnStartZoomModel82aa8[];
extern u8 gSpawnStartZoomModel8Flat1d00[];
extern u8 gSpawnStartZoomModel8FlatFe28[];
extern u8 gSpawnStartZoomModel8Turn6a40[];
extern u8 gSpawnStartZoomModel8Turn6cbc[];
extern u8 gSpawnStartZoomModel8TurnRem62854[];
extern u8 gSpawnStartZoomModel8TurnRem6F50c[];
extern u8 gSpawnStartZoomModel8TurnRem6Fbd4[];
extern u8 gPointDecay45StartA[];
extern u8 gPointDecay45StartB[];
extern u8 gPointDecay45StartC[];
extern u8 gPointDecay45StartD[];
extern u8 gPointDecay45StartE[];
extern u8 gPointDecay45StartF[];
extern u8 gZoomModel6Params08506d44[];
extern u8 gZoomModel6Rem140Params08506d64[];
extern u8 gZoomModel6Rem168Params08506d70[];
extern u8 gZoomModel6Rem190Params08506d7c[];
extern u8 gZoomModel6Tilt45Params08506da8[];
extern u8 gZoomModel8Params08506d4c[];
extern u8 gZoomModel8Tilt22Params08506df8[];
extern u8 gZoomModel8Tilt45Params08506db0[];
extern u8 gZoomModel8Tilt45Params08506db8[];

/*
 * Draws the object's one point (an offset in 1/256 pixels from its position, mirrored when
 * flags bit 7 flips it), then grows it: data[1] (the scale) gains data[0] (the constant growth
 * rate). The record's x scale gets the new scale + 0x20, its y scale the scale - 0x20.
 */
void obj_point1_pm20(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    u32 growth;
    u32 scale;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offsetX;
    s32 pos;
    s32 offset;

    data = obj->data;
    growth = *data++;
    scale = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, blockFlags);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos - offset;
        }
        else
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos + offset;
        }
        pos = obj->posY;
        offset = pt.y;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = pos + offset;
        pos = obj->posZ;
        offset = pt.z;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = pos + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, blockFlags, pt.x, pt.y, pt.z << 14, 0, 0);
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
    scale += growth;
    rec->unk4 = scale + 0x20;
    rec->unk6 = scale + 0x20 - 0x40;
    data = obj->data;
    *data++ = growth;
    *data = scale;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when the
// object faces left) and grows the sprite by a fixed step each frame, drawn 0x20/256 narrower and 0x20/256
// taller than its scale. State in obj->data: the step, the scale, then the piece's x, y, z.
void obj_point1_mp20(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 step;
    u32 scale;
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
    step = *state++;
    scale = *state++;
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
    scale += step;
    rec->unk4 = scale - 0x20;
    rec->unk6 = scale - 0x20 + 0x40;
    state = obj->data;
    *state++ = step;
    *state = scale;
}

/*
 * Draws the object's one point (an offset in 1/256 pixels from its position, mirrored when the
 * object faces left), then grows it: data[1] (the scale) gains data[0] (the growth rate) each
 * frame. The record's x scale gets the new scale, its y scale half of it.
 */
void obj_point1_half(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    u32 growth;
    s32 scale;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offsetX;
    s32 pos;
    s32 offset;

    data = obj->data;
    growth = *data++;
    scale = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, blockFlags);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & POINT1_OBJ_MIRRORED)
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos - offset;
        }
        else
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos + offset;
        }
        pos = obj->posY;
        offset = pt.y;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = pos + offset;
        pos = obj->posZ;
        offset = pt.z;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = pos + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, blockFlags, pt.x, pt.y, pt.z << 14, 0, 0);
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
    scale += growth;
    rec->unk4 = scale;
    rec->unk6 = scale / 2;
    data = obj->data;
    *data++ = growth;
    *data = scale;
}

// One point whose sprite grows and turns: every frame its scale gains zoom (x scale = scale,
// y scale = scale / 3) and its angle is set to spin / 256 of a turn (the other way when mirrored).
// State in obj->data: zoom, scale, spin, then the point's x, y, z.
void obj_point1_turn_a(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 zoom;
    s32 scale;
    u32 spin;
    s32 angle;
    struct PartObj *rec;
    u32 rows;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 srcX;
    s32 base;
    s32 whole;

    state = obj->data;
    zoom = *state++;
    scale = *state++;
    spin = *state++;
    rec = obj->rec;
    pt.oam = rec->model;
    rows = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, rows);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        /* 8.8 offsets to whole pixels around the object, mirrored in x when it faces left */
        if (obj->flags & POINT1_OBJ_MIRRORED)
        {
            base = obj->posX;
            whole = srcX;
            if (whole < 0)
            {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = base - whole;
        }
        else
        {
            base = obj->posX;
            whole = srcX;
            if (whole < 0)
            {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = base + whole;
        }
        base = obj->posY;
        whole = pt.y;
        if (whole < 0)
        {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.y = base + whole;
        base = obj->posZ;
        whole = pt.z;
        if (whole < 0)
        {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.z = base + whole;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, rows, pt.x, pt.y, pt.z << 14, 0, 0);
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
    scale += zoom;
    rec->unk4 = scale;
    rec->unk6 = scale / 3;
    if (obj->flags & POINT1_OBJ_MIRRORED)
    {
        angle = (-spin) << 8;
    }
    else
    {
        angle = spin << 8;
    }
    rec->unkC = angle;
    state = obj->data;
    *state++ = zoom;
    *state++ = scale;
    *state = spin;
}

/*
 * Draws one sprite that grows while held at a fixed angle. obj->data holds the growth per frame,
 * the size and the angle (256 to a turn), then one x/y/z point. The point is mirrored when the
 * object faces left, offset by the object's position and placed on screen through the camera.
 * Each frame the size grows; the sprite is size wide and size/3 high, turned by the angle
 * (mirrored too).
 */
void obj_point1_turn_b(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    u32 growth;
    s32 size;
    u32 angle;
    s32 rotation;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 pos;
    s32 offs;

    data = obj->data;
    growth = *data++;
    size = *data++;
    angle = *data++;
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
        if (obj->flags & POINT1_OBJ_MIRRORED)
        {
            pos = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = pos - offs;
        }
        else
        {
            pos = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = pos + offs;
        }
        pos = obj->posY;
        offs = pt.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.y = pos + offs;
        pos = obj->posZ;
        offs = pt.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.z = pos + offs;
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
    size += growth;
    rec->unk4 = size;
    rec->unk6 = size / 3;
    if (obj->flags & POINT1_OBJ_MIRRORED)
    {
        rotation = (-angle) << 8;
    }
    else
    {
        rotation = angle << 8;
    }
    rec->unkC = rotation;
    data = obj->data;
    *data++ = growth;
    *data++ = size;
    *data = angle;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set) and grows its scale by a constant speed
 * every frame. State in obj->data: the scale speed, the scale, then the offset (x, y, z).
 */
void obj_point1_sum_a(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    u32 scaleSpeed;
    u32 scale;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offsetX;
    s32 pos;
    s32 offset;

    data = obj->data;
    scaleSpeed = *data++;
    scale = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, blockFlags);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos - offset;
        }
        else
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos + offset;
        }
        pos = obj->posY;
        offset = pt.y;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = pos + offset;
        pos = obj->posZ;
        offset = pt.z;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = pos + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, blockFlags, pt.x, pt.y, pt.z << 14, 0, 0);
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
    rec->unk4 = scale;
    rec->unk6 = scale;
    data = obj->data;
    *data++ = scaleSpeed;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and grows (or shrinks) the sprite's scale by a constant step each frame.
   obj->data holds the step, the current scale, then the piece's offset (x, y, z). */
void obj_point1_sum_b(struct Point1Obj *obj)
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

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set) and grows its scale by a constant speed
 * every frame. State in obj->data: the scale speed, the scale, then the offset (x, y, z).
 */
void obj_point1_sum_c(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    u32 scaleSpeed;
    u32 scale;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offsetX;
    s32 pos;
    s32 offset;

    data = obj->data;
    scaleSpeed = *data++;
    scale = *data++;
    rec = obj->rec;
    pt.oam = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, blockFlags);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        /* bit 7: mirrored */
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos - offset;
        }
        else
        {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos + offset;
        }
        pos = obj->posY;
        offset = pt.y;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = pos + offset;
        pos = obj->posZ;
        offset = pt.z;
        if (offset < 0)
        {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = pos + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, blockFlags, pt.x, pt.y, pt.z << 14, 0, 0);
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
    rec->unk4 = scale;
    rec->unk6 = scale;
    data = obj->data;
    *data++ = scaleSpeed;
    *data = scale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   flag 0x80 is set) and shrinks the sprite's scale by a constant step each frame.
   obj->data holds the step, the current scale, then the piece's offset (x, y, z). */
void obj_point1_diff(struct Point1Obj *obj)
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
    scale -= scaleStep;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state++ = scaleStep;
    *state = scale;
}

/* Spawns the one-point effect obj_point1_diff (type 0x11, 1 point, start data gSpawnStartPoint1Diff7a90,
 * 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_08197a90(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x11, obj_point1_diff, 0x20B9, 0, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Diff7a90, 2);
}

// Spawns the point1 sum effect obj_point1_sum_c (kind 9, 1 point, attr 0x20B8, start data
// gSpawnStartPoint1SumC7980, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_08197980(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_sum_c, 0x20B8, 1, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1SumC7980, 2);
}

/* Spawns the point-1 effect obj_point1_sum_b at x, y, z (type 0x9, 1 point, start data
 * gSpawnStartPoint1SumB7870, 2 entries). flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_08197870(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_sum_b, 0x20B8, 0, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1SumB7870, 2);
}

// Spawns the point effect obj_point1_sum_a (kind 7, id 0x20B8, start data gSpawnStartPoint1SumA7760,
// 2 entries, one point) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_08197760(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x7, obj_point1_sum_a, 0x20B8, 0, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1SumA7760, 2);
}

/* Spawns the turning one-point effect obj_point1_turn_b (type 0x9, 1 point, start data
 * gSpawnStartPoint1TurnB7620, 3 entries) at x, y, z. flags goes to fx_obj_spawn's first flag argument; the second is 0. */
void spawn_cb_08197620(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_turn_b, 0x20B7, 0, 0, 1, flags, 0,
                 (u32 *)gSpawnStartPoint1TurnB7620, 3);
}

/* Spawns the point effect obj_point1_turn_a (one point, attr 0x20B7, three start entries from
 * gSpawnStartPoint1TurnA74e0) at (x, y, z). flag goes to the first flag argument of fx_obj_spawn; the
 * second is 0. */
void spawn_cb_081974e0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_turn_a, 0x20B7, 0, 0, 1, flag, 0, (u32 *)gSpawnStartPoint1TurnA74e0,
                 3);
}

/* Spawns the point-1 half effect obj_point1_half at x, y, z (type 0x9, 1 point, start data
 * gSpawnStartPoint1Half73c8, 2 entries). flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_081973c8(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_half, 0x20B5, 1, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Half73c8, 2);
}

/* Spawns the point effect obj_point1_mp20 (type 0x9, 1 point, attr 0x20B6, start data gSpawnStartPoint1Mp2072b0,
 * 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_081972b0(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_mp20, 0x20B6, 1, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Mp2072b0, 2);
}

// Spawns the point effect obj_point1_pm20 (kind 9, id 0x20B6, mode 2, start data gSpawnStartPoint1Pm207198,
// 2 entries, one point) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_08197198(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_pm20, 0x20B6, 2, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Pm207198, 2);
}

// Spawns the pulse-tilt effect obj_pulse_tilt_model4 (kind 0, 4 points, attr 0x20B6, start data
// gSpawnStartPulseTiltModel46f38, 2 entries) at x, y, z. flags goes to the first of fx_obj_spawn's
// flag arguments; the second is 0.
void spawn_cb_08196f38(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_pulse_tilt_model4, 0x20B6, 0, 0, 4, flags, 0,
                 (u32 *)gSpawnStartPulseTiltModel46f38, 2);
}

/* Spawns the model-8 turn effect obj_zoom_model8_turn_6cbc (eight points, attr 0x20B6, three start entries
 * from gSpawnStartZoomModel8Turn6cbc) at (x, y, z). flag goes to the first flag argument of fx_obj_spawn;
 * the second is 0. */
void spawn_cb_08196cbc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model8_turn_6cbc, 0x20B6, 0, 0, 8, flag, 0,
                 (u32 *)gSpawnStartZoomModel8Turn6cbc, 3);
}

// Spawns the zoom-turn model-8 effect obj_zoom_model8_turn_6a40 (8 points, attr 0x20B6, start data
// gSpawnStartZoomModel8Turn6a40, 3 entries) at x, y, z. flags goes to fx_obj_spawn's first flag
// argument; the second is 0.
void spawn_cb_08196a40(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model8_turn_6a40, 0x20B6, 0, 0, 8, flags, 0,
                 (u32 *)gSpawnStartZoomModel8Turn6a40, 3);
}

// Spawns the point effect obj_point1_turn_m4_6900 (1 point, kind 0xD, attr 0x20B5, start data
// gSpawnStartPoint1TurnM46900, 3 words) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_08196900(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xD, obj_point1_turn_m4_6900, 0x20B5, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStartPoint1TurnM46900, 3);
}

/* Spawns the point-1 turn effect obj_point1_turn_p2_67c4 at x, y, z (type 0x9, 1 point, start data
 * gSpawnStartPoint1TurnP267c4, 3 entries). flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_081967c4(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_turn_p2_67c4, 0x20B4, 1, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1TurnP267c4, 3);
}

// Spawns the point1 sum effect obj_point1_sum_66b4 (kind 0xB, 1 point, attr 0x20B4, mode 2, start data
// gSpawnStartPoint1Sum66b4, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_081966b4(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xB, obj_point1_sum_66b4, 0x20B4, 2, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Sum66b4, 2);
}

// Spawns the point effect obj_point1_sum_65a4 (kind 5, id 0x20B4, start data gSpawnStartPoint1Sum65a4,
// 2 entries, one point) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_081965a4(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x5, obj_point1_sum_65a4, 0x20B4, 0, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Sum65a4, 2);
}

/* Spawns the point effect obj_point1_sum_6494 (one point, attr 0x20B3, mode 1, two start entries from
 * gSpawnStartPoint1Sum6494) at (x, y, z). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_08196494(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x5, obj_point1_sum_6494, 0x20B3, 1, 0, 1, flag, flag,
                 (u32 *)gSpawnStartPoint1Sum6494, 2);
}

// Spawns the point1 half-size effect obj_point1_half_637c (kind 9, 1 point, attr 0x20B3, start data
// gSpawnStartPoint1Half637c, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_0819637c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_half_637c, 0x20B3, 0, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Half637c, 2);
}

// Spawns the point-1 divide model (obj_point1_div3_6260) at (x, y, z) with the start data in
// gSpawnStartPoint1Div36260. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_08196260(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_div3_6260, 0x20B0, 4, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Div36260, 2);
}

/* Spawns the one-point sum effect at (x, y, z), starting from gSpawnStartPoint1Sum6150. */
void spawn_cb_08196150(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_sum_6150, 0x20B0, 3, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Sum6150, 2);
}

/* Spawns effect 0xD at (x, y, z) that runs obj_point1_sum_6040, with gSpawnStartPoint1Sum6040 as its start
 * data. flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_08196040(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xD, obj_point1_sum_6040, 0x20B0, 2, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Sum6040, 2);
}

// Spawns the point-1 decay model (obj_point1_decay67_5f1c) at (x, y, z), starting from
// gSpawnStartPoint1Decay675f1c. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_08195f1c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x19, obj_point1_decay67_5f1c, 0x20B0, 3, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Decay675f1c, 2);
}

/* Spawns the point-1 decay effect obj_point1_decay45_5e00 at x, y, z (type 0x21, 1 point, start data
 * gSpawnStartPoint1Decay455e00, 2 entries). flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_08195e00(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x21, obj_point1_decay45_5e00, 0x20B0, 2, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Decay455e00, 2);
}

/* Spawns the one-point zoom-with-acceleration effect at (x, y, z), with its step values from
 * gPoint1ValueStepParams08506e08. */
void spawn_cb_08195cd0(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x19, obj_point1_zoom23_acc_5cd0, 0x20B0, 4, 0, 1, flags, flags,
                 (u32 *)gPoint1ValueStepParams08506e08, 2);
}

// Spawns the point-1 decay effect obj_point1_decay_5ba4 (1 point, attr 0x20B0, start data
// gPoint1PhaseDecayParams08506e00, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's
// flag arguments.
void spawn_cb_08195ba4(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x19, obj_point1_decay_5ba4, 0x20B0, 1, 0, 1, flags, flags,
                 (u32 *)gPoint1PhaseDecayParams08506e00, 2);
}

/* Spawns the model-8 tilt effect obj_zoom_model8_tilt22_595c (eight points, attr 0x20B0, mode 0, two start
 * entries from gZoomModel8Tilt22Params08506df8) at (x, y, z). flag goes to both of fx_obj_spawn's flag
 * arguments. */
void spawn_cb_0819595c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xB, obj_zoom_model8_tilt22_595c, 0x20B0, 0, 0, 8, flag, flag,
                 (u32 *)gZoomModel8Tilt22Params08506df8, 2);
}

// Spawns the point1 sum effect obj_point1_sum_584c (kind 0x11, 1 point, attr 0x20AF, mode 2, phase data
// gPoint1PhaseParams08506df0, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_0819584c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x11, obj_point1_sum_584c, 0x20AF, 2, 0, 1, flags, flags,
                 (u32 *)gPoint1PhaseParams08506df0, 2);
}

// Spawns the point-1 sum model (obj_point1_sum_573c) at (x, y, z) with the phase parameters in
// gPoint1PhaseParams08506de8. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_0819573c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_sum_573c, 0x20AF, 3, 0, 1, flags, flags,
                 (u32 *)gPoint1PhaseParams08506de8, 2);
}

// Spawns the point-1 sum model (obj_point1_sum_562c) at (x, y, z) with the phase parameters in
// gPoint1PhaseParams08506de0. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_0819562c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_sum_562c, 0x20AF, 3, 0, 1, flags, flags,
                 (u32 *)gPoint1PhaseParams08506de0, 2);
}

/* Spawns the one-point sum effect at (x, y, z) with the phase params from gPoint1PhaseParams08506dd8. */
void spawn_cb_0819551c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_sum_551c, 0x20AF, 3, 0, 1, flags, flags,
                 (u32 *)gPoint1PhaseParams08506dd8, 2);
}

// Spawns the point-1 sum effect obj_point1_sum_540c (1 point, attr 0x20AF, start data
// gPoint1PhaseParams08506dd0, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's
// flag arguments.
void spawn_cb_0819540c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_sum_540c, 0x20AF, 1, 0, 1, flags, flags,
                 (u32 *)gPoint1PhaseParams08506dd0, 2);
}

// Spawns the point1 sum effect obj_point1_sum_52fc (kind 9, 1 point, attr 0x20AF, mode 1, phase data
// gPoint1PhaseParams08506dc8, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_081952fc(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_sum_52fc, 0x20AF, 1, 0, 1, flags, flags,
                 (u32 *)gPoint1PhaseParams08506dc8, 2);
}

/* Spawns the point-1 sum effect obj_point1_sum_51ec at x, y, z (type 0xD, 1 point, phase data
 * gPoint1PhaseParams08506dc0, 2 entries). flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_081951ec(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xD, obj_point1_sum_51ec, 0x20AF, 2, 0, 1, flags, flags,
                 (u32 *)gPoint1PhaseParams08506dc0, 2);
}

// Spawns the 8-model tilt-45 zoom point (obj_zoom_model8_tilt45_4fb0) at (x, y, z) with the
// parameters in gZoomModel8Tilt45Params08506db8. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_08194fb0(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xB, obj_zoom_model8_tilt45_4fb0, 0x20AF, 4, 0, 8, flags, flags,
                 (u32 *)gZoomModel8Tilt45Params08506db8, 2);
}

// Spawns the eight-sprite zoom effect obj_zoom_model8_tilt45_4d74 (kind 0xB, id 0x20AF, 8 points, start data
// gZoomModel8Tilt45Params08506db0, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag
// arguments.
void spawn_cb_08194d74(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xB, obj_zoom_model8_tilt45_4d74, 0x20AF, 0, 0, 8, flags, flags,
                 (u32 *)gZoomModel8Tilt45Params08506db0, 2);
}

/* Spawns the model-6 tilt effect obj_zoom_model6_tilt45_4b38 (six points, attr 0x20AF, mode 0, two start
 * entries from gZoomModel6Tilt45Params08506da8) at (x, y, z). flag goes to both of fx_obj_spawn's flag
 * arguments. */
void spawn_cb_08194b38(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xB, obj_zoom_model6_tilt45_4b38, 0x20AF, 0, 0, 6, flag, flag,
                 (u32 *)gZoomModel6Tilt45Params08506da8, 2);
}

/* Spawns the point effect obj_point1_sum_4a28 (type 0x5, 1 point, attr 0x20AE, mode 2, start data
 * gPoint1PhaseParams08506da0, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_08194a28(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x5, obj_point1_sum_4a28, 0x20AE, 2, 0, 1, flags, flags,
                 (u32 *)gPoint1PhaseParams08506da0, 2);
}

// Spawns the point effect obj_point1_sum_4918 (1 point, kind 5, attr 0x20AE, mode 2, phase params
// gPoint1PhaseParams08506d98, 2 words) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_08194918(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x5, obj_point1_sum_4918, 0x20AE, 2, 0, 1, flag, flag,
                 (u32 *)gPoint1PhaseParams08506d98, 2);
}

// Spawns the point-1 sum effect obj_point1_sum_4808 (1 point, attr 0x20AE, start data
// gPoint1PhaseParams08506d90, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's
// flag arguments.
void spawn_cb_08194808(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_sum_4808, 0x20AE, 1, 0, 1, flags, flags,
                 (u32 *)gPoint1PhaseParams08506d90, 2);
}

/* Spawns the point effect obj_point1_sum_46f8 (one point, attr 0x20AE, mode 1, two start entries from
 * gPoint1PhaseParams08506d88) at (x, y, z). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_081946f8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_sum_46f8, 0x20AE, 1, 0, 1, flag, flag,
                 (u32 *)gPoint1PhaseParams08506d88, 2);
}

/* Spawns the 6-piece rem190 point object at (x, y, z) that runs obj_zoom_model6_rem190.
   The angle table is filled only when flags is 0. */
void spawn_cb_08194514(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model6_rem190, 0x207D, 10, 0, 6, flags, flags,
                 (u32 *)gZoomModel6Rem190Params08506d7c, 3);
}

// Spawns the 6-model zoom point (obj_zoom_model6_rem168) at (x, y, z) with the parameters in
// gZoomModel6Rem168Params08506d70. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_08194330(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model6_rem168, 0x207D, 10, 0, 6, flags, flags,
                 (u32 *)gZoomModel6Rem168Params08506d70, 3);
}

/* Spawns the six-point model-6 zoom effect at (x, y, z), starting from gZoomModel6Rem140Params08506d64. */
void spawn_cb_0819414c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model6_rem140, 0x207D, 10, 0, 6, flags, flags,
                 (u32 *)gZoomModel6Rem140Params08506d64, 3);
}

/* Spawns the point effect obj_point1_sum_403c (type 0x9, 1 point, attr 0x20AE, mode 1, start data
 * gPoint1PhaseParams08506d5c, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_0819403c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_sum_403c, 0x20AE, 1, 0, 1, flags, flags,
                 (u32 *)gPoint1PhaseParams08506d5c, 2);
}

// Spawns the point-1 sum effect obj_point1_sum_3f2c (1 point, attr 0x20AE, start data
// gPoint1PhaseParams08506d54, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's
// flag arguments.
void spawn_cb_08193f2c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x9, obj_point1_sum_3f2c, 0x20AE, 1, 0, 1, flags, flags,
                 (u32 *)gPoint1PhaseParams08506d54, 2);
}

/* Spawns the zoom effect obj_zoom_model8 at x, y, z (type 0, 8 points, params gZoomModel8Params08506d4c,
 * 2 entries). flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_08193cf8(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model8, 0x20AE, 0, 0, 8, flags, flags,
                 (u32 *)gZoomModel8Params08506d4c, 2);
}

// Spawns the model effect obj_zoom_model6 (6 points, kind 0, attr 0x20AE, params gZoomModel6Params08506d44,
// 2 words) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_08193ac4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model6, 0x20AE, 0, 0, 6, flag, flag, (u32 *)gZoomModel6Params08506d44,
                 2);
}

// Spawns the point1 remainder-190 effect (obj_point1_rem190_39a4) at (x, y, z) with the start
// data in gPointDecay45StartF. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_081939a4(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_point1_rem190_39a4, 0x207D, 13, 0, 1, flags, flags,
                 (u32 *)gPointDecay45StartF, 2);
}

// Spawns the point-1 remainder-190 effect (obj_point1_rem190_3884) at (x, y, z) with the start
// data in gPointDecay45StartE. flags goes to the first flag argument of fx_obj_spawn; the second is 0.
void spawn_cb_08193884(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_point1_rem190_3884, 0x207D, 13, 0, 1, flags, 0, (u32 *)gPointDecay45StartE,
                 2);
}

// Spawns the point-1 shrink model (obj_point1_rem168_3764) at (x, y, z), starting from
// gPointDecay45StartD. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_08193764(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_point1_rem168_3764, 0x207D, 13, 0, 1, flags, flags,
                 (u32 *)gPointDecay45StartD, 2);
}

// Spawns the point1 model (obj_point1_rem168_3644) at (x, y, z); flags sets its bit 7.
void spawn_cb_08193644(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_point1_rem168_3644, 0x207D, 13, 0, 1, flags, 0, (u32 *)gPointDecay45StartC,
                 2);
}

/* Spawns a single-point object at (x, y, z) that runs obj_point1_rem140. The angle table is
   filled only when flags is 0. */
void spawn_cb_08193524(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_point1_rem140, 0x207D, 13, 0, 1, flags, flags, (u32 *)gPointDecay45StartB,
                 2);
}

/* Spawns the one-point effect at (x, y, z) that uses the table gPointDecay45StartA (flags, second flag 0). */
void spawn_cb_08193404(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_point1_rem140_3404, 0x207D, 13, 0, 1, flags, 0, (u32 *)gPointDecay45StartA,
                 2);
}

// Spawns the one-point zoom effect obj_point1_zoom_step35_32b8 (kind 0x25, id 0x20AC, start data
// gPoint1ZoomStep35Params08506d08, 3 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag
// arguments.
void spawn_cb_081932b8(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x25, obj_point1_zoom_step35_32b8, 0x20AC, 0, 0, 1, flags, flags,
                 (u32 *)gPoint1ZoomStep35Params08506d08, 3);
}

/* Spawns the point effect obj_point1_zoom_step_half_3170 (one point, attr 0x20AC, mode 1, three start
 * entries from gSpawnStartPoint1ZoomStepHalf3170) at (x, y, z). flag goes to both of fx_obj_spawn's flag
 * arguments. */
void spawn_cb_08193170(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x25, obj_point1_zoom_step_half_3170, 0x20AC, 1, 0, 1, flag, flag,
                 (u32 *)gSpawnStartPoint1ZoomStepHalf3170, 3);
}

/* Spawns the point effect obj_point1_decay31_3064 (type 0x15, 1 point, attr 0x20AC, mode 3, start data
 * gSpawnStartPoint1Decay313064, 1 entry) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_08193064(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x15, obj_point1_decay31_3064, 0x20AC, 3, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Decay313064, 1);
}

// Spawns the point-1 decay effect obj_point1_decay31_2f58 (1 point, attr 0x20AC, start data
// gSpawnStartPoint1Decay312f58, 1 entry) at x, y, z. flags goes to both of fx_obj_spawn's
// flag arguments.
void spawn_cb_08192f58(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x15, obj_point1_decay31_2f58, 0x20AC, 2, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1Decay312f58, 1);
}

// Spawns the pulsing, turning model effect obj_pulse_tilt_turn4 (4 points, kind 0, attr 0x20AB, start data
// gSpawnStartPulseTiltTurn42cdc, 3 words) at x, y, z. flag goes to fx_obj_spawn's first flag argument; the
// second is 0.
void spawn_cb_08192cdc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x0, obj_pulse_tilt_turn4, 0x20AB, 0, 0, 4, flag, 0,
                 (u32 *)gSpawnStartPulseTiltTurn42cdc, 3);
}

// Spawns the zoom-model-8 effect obj_zoom_model8_2aa8 (8 points, kind 0, attr 0x20AA, start data
// gSpawnStartZoomModel82aa8, 2 words) at x, y, z. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_08192aa8(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model8_2aa8, 0x20AA, 0, 0, 8, flags, flags,
                 (u32 *)gSpawnStartZoomModel82aa8, 2);
}

// Spawns a zoom-model-8 object that turns and removes itself, at (x, y, z). Its start data
// gSpawnStartZoomModel8TurnRem62854 holds 4 words; flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_08192854(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xF, obj_zoom_model8_turn_rem6, 0x20AA, 1, 0, 8, flags, flags,
                 (u32 *)gSpawnStartZoomModel8TurnRem62854, 4);
}

/* Spawns the point effect obj_point1_zoom_step15 (type 0x13, 1 point, attr 0x20AA, mode 2, start data
 * gSpawnStartPoint1ZoomStep152734, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_08192734(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x13, obj_point1_zoom_step15, 0x20AA, 2, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1ZoomStep152734, 2);
}

// Spawns the point1 zoom-step-31 effect (obj_point1_zoom_step31) at (x, y, z) with the start
// data in gSpawnStartPoint1ZoomStep312614. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_08192614(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xB, obj_point1_zoom_step31, 0x20AA, 3, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1ZoomStep312614, 2);
}

/* Spawns the model-4 spin effect obj_spin_model4_plus3 (four points, attr 0x20A8, mode 0, three start
 * entries from gSpawnStartSpinModel4Plus323c8) at (x, y, z). flag goes to both of fx_obj_spawn's flag
 * arguments. */
void spawn_cb_081923c8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x0, obj_spin_model4_plus3, 0x20A8, 0, 0, 4, flag, flag,
                 (u32 *)gSpawnStartSpinModel4Plus323c8, 3);
}

// Spawns the spin effect obj_spin_model4_minus3 (4 points, attr 0x20A9, start data
// gSpawnStartSpinModel4Minus3217c, 3 entries) at x, y, z. flags goes to both of fx_obj_spawn's
// flag arguments.
void spawn_cb_0819217c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_spin_model4_minus3, 0x20A9, 0, 0, 4, flags, flags,
                 (u32 *)gSpawnStartSpinModel4Minus3217c, 3);
}

// Spawns the point effect obj_point1_rem_step21_2058 (1 point, kind 0x13, attr 0x20A9, mode 1, start data
// gSpawnStartPoint1RemStep212058, 2 words) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_08192058(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_point1_rem_step21_2058, 0x20A9, 1, 0, 1, flag, flag,
                 (u32 *)gSpawnStartPoint1RemStep212058, 2);
}

/* Spawns the point effect obj_point1_rem_step27_1f34 (type 0x11, 1 point, attr 0x20A9, mode 2, start data
 * gSpawnStartPoint1RemStep271f34, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_08191f34(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x11, obj_point1_rem_step27_1f34, 0x20A9, 2, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1RemStep271f34, 2);
}

/* Spawns the flat zoom-model8 effect (obj_zoom_model8_flat_1d00, 8 entries from
 * gSpawnStartZoomModel8Flat1d00, key 0x20A8) at (x, y, z). flags goes to both of fx_obj_spawn's flag
 * arguments. */
void spawn_cb_08191d00(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model8_flat_1d00, 0x20A8, 0, 0, 8, flags, flags,
                 (u32 *)gSpawnStartZoomModel8Flat1d00, 2);
}

// Spawns the turning zoom effect obj_zoom_model4_turn_rem6_1aac (4 points, attr 0x20A8, start data
// gSpawnStartZoomModel4TurnRem61aac, 4 entries) at x, y, z. flags goes to both of fx_obj_spawn's
// flag arguments.
void spawn_cb_08191aac(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xF, obj_zoom_model4_turn_rem6_1aac, 0x20A8, 4, 0, 4, flags, flags,
                 (u32 *)gSpawnStartZoomModel4TurnRem61aac, 4);
}

// Spawns the model effect obj_zoom_model4_turn_rem6_1858 (4 points, kind 0xF, attr 0x20A8, mode 1, start data
// gSpawnStartZoomModel4TurnRem61858, 4 words) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_08191858(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xF, obj_zoom_model4_turn_rem6_1858, 0x20A8, 1, 0, 4, flag, flag,
                 (u32 *)gSpawnStartZoomModel4TurnRem61858, 4);
}

/* Spawns the point effect obj_point1_rem_step15_1738 (type 0x13, 1 point, attr 0x20A8, mode 2, start data
 * gSpawnStartPoint1RemStep151738, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_08191738(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x13, obj_point1_rem_step15_1738, 0x20A8, 2, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1RemStep151738, 2);
}

// Spawns the point1 step-31 model (obj_point1_rem_step31_1618) at (x, y, z);
// flags sets both the bit 7 and bit 6 of the spawned object.
void spawn_cb_08191618(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xB, obj_point1_rem_step31_1618, 0x20A8, 3, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1RemStep311618, 2);
}

/* Spawns the flat zoom-model6 effect (obj_zoom_model6_flat_13e4, 6 entries from
 * gSpawnStartZoomModel6Flat13e4, key 0x20A8) at (x, y, z). flags goes to both of fx_obj_spawn's flag
 * arguments. */
void spawn_cb_081913e4(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model6_flat_13e4, 0x20A8, 0, 0, 6, flags, flags,
                 (u32 *)gSpawnStartZoomModel6Flat13e4, 2);
}

// Spawns the model effect obj_zoom_model4_turn_rem6_1190 (4 points, kind 0xF, attr 0x20A8, mode 4, start data
// gSpawnStartZoomModel4TurnRem61190, 4 words) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_08191190(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xF, obj_zoom_model4_turn_rem6_1190, 0x20A8, 4, 0, 4, flag, flag,
                 (u32 *)gSpawnStartZoomModel4TurnRem61190, 4);
}

// Spawns the turning zoom-model4 effect obj_zoom_model4_turn_rem6_0f3c (4 words from
// gSpawnStartZoomModel4TurnRem60f3c, key 0x20A8) at (x, y, z). flags goes to both flag arguments of
// fx_obj_spawn.
void spawn_cb_08190f3c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xF, obj_zoom_model4_turn_rem6_0f3c, 0x20A8, 1, 0, 4, flags, flags,
                 (u32 *)gSpawnStartZoomModel4TurnRem60f3c, 4);
}

/* Spawns the zoom-turn effect obj_zoom_model4_turn45_0d00 (type 0x0, 4 points, attr 0x20A8, mode 0, start data
 * gSpawnStartZoomModel4Turn450d00, 2 entries) at x, y, z. flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_08190d00(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model4_turn45_0d00, 0x20A8, 0, 0, 4, flags, flags,
                 (u32 *)gSpawnStartZoomModel4Turn450d00, 2);
}

/* Spawns the zoom-and-turn effect obj_zoom_model3_turn_rem6_0aac at (x, y, z); flags goes to both of
 * fx_obj_spawn's flag arguments. */
void spawn_cb_08190aac(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xF, obj_zoom_model3_turn_rem6_0aac, 0x20A8, 4, 0, 3, flags, flags,
                 (u32 *)gSpawnStartZoomModel3TurnRem60aac, 4);
}

/* Spawns a 3-point turning zoom-model3 object at (x, y, z) that runs
   obj_zoom_model3_turn_rem6_0858. The angle table is filled only when flags is 0. */
void spawn_cb_08190858(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xF, obj_zoom_model3_turn_rem6_0858, 0x20A8, 1, 0, 3, flags, flags,
                 (u32 *)gSpawnStartZoomModel3TurnRem60858, 4);
}

// Spawns the flat model effect obj_zoom_model2_flat_0624 (2 points, kind 0, attr 0x20A8, start data
// gSpawnStartZoomModel2Flat0624, 2 words) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_08190624(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model2_flat_0624, 0x20A8, 0, 0, 2, flag, flag,
                 (u32 *)gSpawnStartZoomModel2Flat0624, 2);
}

/* Spawns the turning zoom-model2 effect (obj_zoom_model2_turn_rem6_03d0, 2 entries from
 * gSpawnStartZoomModel2TurnRem603d0, variant 4, kind 0xF) at (x, y, z). flags goes to both of
 * fx_obj_spawn's flag arguments. */
void spawn_cb_081903d0(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xF, obj_zoom_model2_turn_rem6_03d0, 0x20A8, 4, 0, 2, flags, flags,
                 (u32 *)gSpawnStartZoomModel2TurnRem603d0, 4);
}

// Spawns the two-sprite turning effect (obj_zoom_model2_turn_rem6_017c) at (x, y, z) with the
// start data gSpawnStartZoomModel2TurnRem6017c. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_0819017c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xF, obj_zoom_model2_turn_rem6_017c, 0x20A8, 1, 0, 2, flags, flags,
                 (u32 *)gSpawnStartZoomModel2TurnRem6017c, 4);
}

// Spawns the point-1 zoom/step effect obj_point1_zoom_step31_005c (1 point, kind 0x13, attr 0x20A8, mode 2,
// start
// data gSpawnStartPoint1ZoomStep31005c, 2 words) at x, y, z. flags goes to both flag arguments of
// fx_obj_spawn.
void spawn_cb_0819005c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x13, obj_point1_zoom_step31_005c, 0x20A8, 2, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1ZoomStep31005c, 2);
}

/* Spawn callback for the flat zoom effect: places the 8-piece obj_zoom_model8_flat_fe28 effect at
   (posX, posY, posH) with the given mirror flags. */
void spawn_cb_0818fe28(u32 posX, u32 posY, u32 posH, u32 flags)
{
    fx_obj_spawn(posX, posY, posH, 0x0, obj_zoom_model8_flat_fe28, 0x20A7, 0, 0, 8, flags, flags,
                 (u32 *)gSpawnStartZoomModel8FlatFe28, 2);
}

// Spawns the zoom-model8 turn effect (obj_zoom_model8_turn_rem6_fbd4) at (x, y, z) with the start
// data in gSpawnStartZoomModel8TurnRem6Fbd4. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_0818fbd4(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xF, obj_zoom_model8_turn_rem6_fbd4, 0x20A7, 1, 0, 8, flags, flags,
                 (u32 *)gSpawnStartZoomModel8TurnRem6Fbd4, 4);
}

// Spawns the point effect obj_point1_zoom_step15_fab4 (1 point, kind 0x13, attr 0x20A7, mode 2, start data
// gSpawnStartPoint1ZoomStep15Fab4, 2 words) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_cb_0818fab4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_point1_zoom_step15_fab4, 0x20A7, 2, 0, 1, flag, flag,
                 (u32 *)gSpawnStartPoint1ZoomStep15Fab4, 2);
}

// Spawns a point-1 zoom/step object (obj_point1_zoom_step31_f994) at (x, y, z). Its start data
// gSpawnStartPoint1ZoomStep31F994 holds 2 words; flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_0818f994(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xB, obj_point1_zoom_step31_f994, 0x20A7, 3, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1ZoomStep31F994, 2);
}

/* Spawns the flat zoom-model6 effect (obj_zoom_model6_flat_f760, 6 entries from
 * gSpawnStartZoomModel6FlatF760, key 0x20A7) at (x, y, z). flags goes to both of fx_obj_spawn's flag
 * arguments. */
void spawn_cb_0818f760(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model6_flat_f760, 0x20A7, 0, 0, 6, flags, flags,
                 (u32 *)gSpawnStartZoomModel6FlatF760, 2);
}

// Spawns the 8-piece turning zoom model (obj_zoom_model8_turn_rem6_f50c) at (x, y, z), starting from
// gSpawnStartZoomModel8TurnRem6F50c. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_0818f50c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xF, obj_zoom_model8_turn_rem6_f50c, 0x20A7, 1, 0, 8, flags, flags,
                 (u32 *)gSpawnStartZoomModel8TurnRem6F50c, 4);
}

// Spawns the zoom-model-4 effect obj_zoom_model4_turn45_f2d0 (4 points, kind 0, attr 0x20A7, start data
// gSpawnStartZoomModel4Turn45F2d0, 2 words) at x, y, z. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_0818f2d0(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model4_turn45_f2d0, 0x20A7, 0, 0, 4, flags, flags,
                 (u32 *)gSpawnStartZoomModel4Turn45F2d0, 2);
}

// Spawns the zoom-model6 turn object (obj_zoom_model6_turn_rem6_f07c) at (x, y, z);
// flags sets both the bit 7 and bit 6 of the spawned object.
void spawn_cb_0818f07c(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xF, obj_zoom_model6_turn_rem6_f07c, 0x20A7, 1, 0, 6, flags, flags,
                 (u32 *)gSpawnStartZoomModel6TurnRem6F07c, 4);
}

/* Spawns the flat zoom-model2 effect (obj_zoom_model2_flat_ee48, 2 entries from
 * gSpawnStartZoomModel2FlatEe48, key 0x20A7) at (x, y, z). flags goes to both of fx_obj_spawn's flag
 * arguments. */
void spawn_cb_0818ee48(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x0, obj_zoom_model2_flat_ee48, 0x20A7, 0, 0, 2, flags, flags,
                 (u32 *)gSpawnStartZoomModel2FlatEe48, 2);
}

// Spawns the 5-piece turning zoom model (obj_zoom_model5_turn_rem6_ebf4) at (x, y, z), starting from
// gSpawnStartZoomModel5TurnRem6Ebf4. flags goes to both flag arguments of fx_obj_spawn.
void spawn_cb_0818ebf4(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0xF, obj_zoom_model5_turn_rem6_ebf4, 0x20A7, 1, 0, 5, flags, flags,
                 (u32 *)gSpawnStartZoomModel5TurnRem6Ebf4, 4);
}

/* Spawns the point-1 zoom/step effect obj_point1_zoom_step31_ead4 at (x, y, z), with its start data
 * in gSpawnStartPoint1ZoomStep31Ead4 (2 words). flags goes to both of fx_obj_spawn's flag arguments. */
void spawn_cb_0818ead4(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0x13, obj_point1_zoom_step31_ead4, 0x20A7, 2, 0, 1, flags, flags,
                 (u32 *)gSpawnStartPoint1ZoomStep31Ead4, 2);
}
