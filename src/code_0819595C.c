#include "global.h"
#include "ram_routines.h"
#include "point1_obj.h"
#include "effect/point_model_decay45.h"
#include "effect/point_model_tilt45.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"

/*
 * Draws the object's eight points: each is turned 45 degrees about the vertical axis, tilted 22.5
 * degrees, scaled by the zoom, and mirrored in x when flags bit 7 is set. Then the zoom grows by
 * zoom_step, which shrinks to 2/3 each frame.
 */
void obj_zoom_model8_tilt22_595c(struct Point1Obj *obj)
{
    struct Point1Local pt;
    struct PartObj *rec;
    s32 zoom;
    s32 zoom_step;
    u32 *words;
    u32 block_flags;
    u32 model_saved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 in_x;
    s32 sx;
    s32 sz;
    s32 yaw_x;
    s32 yaw_z;
    s32 acc;
    s32 dx;
    s32 sy;
    s32 cos16;

    words = obj->data;
    zoom = *words++;
    zoom_step = *words++;
    rec = obj->rec;
    pt.model = rec->model;
    block_flags = block_flag_byte(rec);
    model_saved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, block_flags);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 8; i++) {
        in_x = *words++;
        pt.x = in_x;
        pt.y = *words++;
        pt.z = *words++;
        sx = (in_x * zoom) / 0x100;
        pt.x = sx;
        sy = (pt.y * zoom) / 0x100;
        pt.y = sy;
        sz = (pt.z * zoom) / 0x100;
        pt.z = sz;
        acc = sz;
        acc = acc * (gCosineTable[32] / 0x40);
        yaw_z = (acc - (gSineTable[32] / 0x40) * sx) / 0x100;
        pt.z = yaw_z;
        yaw_x = (sx * (gCosineTable[32] / 0x40) + (gSineTable[32] / 0x40) * sz) / 0x100;
        pt.x = yaw_x;
        acc = sy;
        acc = acc * (gCosineTable[16] / 0x40);
        pt.y = (acc - (gSineTable[16] / 0x40) * yaw_z) / 0x100;
        cos16 = gCosineTable[16] / 0x40;
        acc = yaw_z;
        acc = acc * cos16;
        pt.z = (acc + ((gSineTable[16] / 0x40) * sy)) / 0x100;

        if (obj->flags & 0x80) {
            acc = obj->posX;
            dx = yaw_x;
            if (dx < 0) {
                dx += 0xFF;
            }
            dx >>= 8;
            pt.x = acc - dx;
        } else {
            acc = obj->posX;
            dx = yaw_x;
            if (dx < 0) {
                dx += 0xFF;
            }
            dx >>= 8;
            pt.x = acc + dx;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, block_flags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!model_saved) {
            pt.model = gModelCtx->model;
            model_saved = 1;
        }
    }
    if (model_saved) {
        gModelCtx->model = pt.model;
    }
    zoom += zoom_step;
    zoom_step = (zoom_step * 2) / 3;
    words = obj->data;
    *words++ = zoom;
    *words = zoom_step;
}

/*
 * Draws the object's one point (an offset in 1/256 pixels from its position, mirrored when
 * flags bit 7 flips it), then grows it: data[1] (the scale) gains data[0] (the growth rate),
 * which shrinks to 6/7 each frame. The record's x scale gets the new scale, its y scale a third.
 */
void obj_point1_decay_5ba4(struct Point1Obj *obj)
{
    struct Point1Local pt;
    u32 *data;
    s32 growth;
    s32 scale;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *pz;
    u32 *pmodel;
    s32 *py;
    s32 offsetX;
    s32 pos;
    s32 offset;

    data = obj->data;
    growth = *data++;
    scale = *data++;
    rec = obj->rec;
    pt.model = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, blockFlags);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 1; i++) {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80) {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos - offset;
        } else {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos + offset;
        }
        pos = obj->posY;
        offset = pt.y;
        if (offset < 0) {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = pos + offset;
        pos = obj->posZ;
        offset = pt.z;
        if (offset < 0) {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = pos + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, blockFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    scale += growth;
    growth = growth * 6 / 7;
    rec->unk4 = scale;
    rec->unk6 = scale / 3;
    data = obj->data;
    *data++ = growth;
    *data = scale;
}

/*
 * Draws the object's point: it sits at its position plus the offset from its data (x mirrored when flags bit 7 is
 * set), and the zoom grows by zoomStep. zoomStep shrinks to 2/3 each frame, so the zoom eases out.
 */
void obj_point1_zoom23_acc_5cd0(struct Point1Obj *obj)
{
    struct Point1Local point;
    u32 *data;
    s32 zoomStep;
    s32 zoom;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *pz;
    u32 *pmodel;
    s32 *py;
    s32 offsetX;
    s32 base;
    s32 offset;

    data = obj->data;
    zoomStep = *(data++);
    zoom = *(data++);
    rec = obj->rec;
    point.model = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)point.model, blockFlags);
    py = &point.y;
    pz = &point.z;
    pmodel = &point.model;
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
            point.model = gModelCtx->model;
            modelSaved = 1;
        }
    }

    if (modelSaved)
    {
        gModelCtx->model = point.model;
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
    struct Point1Local pt;
    u32 *state;
    s32 scaleSpeed;
    u32 scale;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offX;
    s32 base;
    s32 ofs;

    state = obj->data;
    scaleSpeed = *state++;
    scale = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 1; i++) {
        offX = *state++;
        pt.x = offX;
        pt.y = *state++;
        pt.z = *state++;

        /* flags bit 7: mirrored in x */
        if (obj->flags & 0x80) {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base - ofs;
        } else {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base + ofs;
        }
        base = obj->posY;
        ofs = pt.y;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = base + ofs;
        base = obj->posZ;
        ofs = pt.z;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = base + ofs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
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
    struct Point1Local pt;
    u32 *state;
    s32 growSpeed;
    u32 spriteScale;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 srcX;
    s32 pos;
    s32 t;

    state = obj->data;
    growSpeed = *state++;
    spriteScale = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 1; piece++) {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        /* bit 7: mirrored */
        if (obj->flags & 0x80) {
            pos = obj->posX;
            t = srcX;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            pt.x = pos - t;
        } else {
            pos = obj->posX;
            t = srcX;
            if (t < 0) {
                t += 0xFF;
            }
            t >>= 8;
            pt.x = pos + t;
        }
        pos = obj->posY;
        t = pt.y;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        pt.y = pos + t;
        pos = obj->posZ;
        t = pt.z;
        if (t < 0) {
            t += 0xFF;
        }
        t >>= 8;
        pt.z = pos + t;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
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
    struct Point1Local pt;
    u32 *state;
    u32 scaleStep;
    u32 scale;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offX;
    s32 base;
    s32 ofs;

    state = obj->data;
    scaleStep = *state++;
    scale = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 1; i++) {
        offX = *state++;
        pt.x = offX;
        pt.y = *state++;
        pt.z = *state++;
        if (obj->flags & 0x80) {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base - ofs;
        } else {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base + ofs;
        }
        base = obj->posY;
        ofs = pt.y;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = base + ofs;
        base = obj->posZ;
        ofs = pt.z;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = base + ofs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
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
    struct Point1Local pt;
    u32 *data;
    u32 scaleSpeed;
    u32 scale;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offsetX;
    s32 pos;
    s32 offset;

    data = obj->data;
    scaleSpeed = *data++;
    scale = *data++;
    rec = obj->rec;
    pt.model = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, blockFlags);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 1; i++) {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        /* bit 7: mirrored */
        if (obj->flags & 0x80) {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos - offset;
        } else {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos + offset;
        }
        pos = obj->posY;
        offset = pt.y;
        if (offset < 0) {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = pos + offset;
        pos = obj->posZ;
        offset = pt.z;
        if (offset < 0) {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = pos + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, blockFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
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
    struct Point1Local pt;
    u32 *data;
    u32 growth;
    s32 scale;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offsetX;
    s32 pos;
    s32 offset;

    data = obj->data;
    growth = *data++;
    scale = *data++;
    rec = obj->rec;
    pt.model = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, blockFlags);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 1; i++) {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80) {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos - offset;
        } else {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos + offset;
        }
        pos = obj->posY;
        offset = pt.y;
        if (offset < 0) {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = pos + offset;
        pos = obj->posZ;
        offset = pt.z;
        if (offset < 0) {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = pos + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, blockFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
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
    struct Point1Local pt;
    u32 *data;
    u32 growth;
    s32 scale;
    struct PartObj *rec;
    u32 blockFlags;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offsetX;
    s32 pos;
    s32 offset;

    data = obj->data;
    growth = *data++;
    scale = *data++;
    rec = obj->rec;
    pt.model = rec->model;
    blockFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, blockFlags);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 1; i++) {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80) {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos - offset;
        } else {
            pos = obj->posX;
            offset = offsetX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = pos + offset;
        }
        pos = obj->posY;
        offset = pt.y;
        if (offset < 0) {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = pos + offset;
        pos = obj->posZ;
        offset = pt.z;
        if (offset < 0) {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = pos + offset;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, blockFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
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
    struct Point1Local pt;
    u32 *state;
    u32 scaleStep;
    u32 scale;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offX;
    s32 base;
    s32 ofs;

    state = obj->data;
    scaleStep = *state++;
    scale = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 1; i++) {
        offX = *state++;
        pt.x = offX;
        pt.y = *state++;
        pt.z = *state++;
        if (obj->flags & 0x80) {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base - ofs;
        } else {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base + ofs;
        }
        base = obj->posY;
        ofs = pt.y;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = base + ofs;
        base = obj->posZ;
        ofs = pt.z;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = base + ofs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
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
    struct Point1Local pt;
    u32 *state;
    u32 scaleStep;
    u32 scale;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offX;
    s32 base;
    s32 ofs;

    state = obj->data;
    scaleStep = *state++;
    scale = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 1; i++) {
        offX = *state++;
        pt.x = offX;
        pt.y = *state++;
        pt.z = *state++;
        if (obj->flags & 0x80) {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base - ofs;
        } else {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base + ofs;
        }
        base = obj->posY;
        ofs = pt.y;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = base + ofs;
        base = obj->posZ;
        ofs = pt.z;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = base + ofs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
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
    struct Point1Local pt;
    u32 *state;
    u32 scaleStep;
    u32 scale;
    struct PartObj *rec;
    u32 partCount;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offsetX;
    s32 pos;
    s32 ofs;

    state = obj->data;
    scaleStep = *state++;
    scale = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    partCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, partCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 1; piece++) {
        offsetX = *state++;
        pt.x = offsetX;
        pt.y = *state++;
        pt.z = *state++;
        /* bit 7: mirrored */
        if (obj->flags & 0x80) {
            pos = obj->posX;
            ofs = offsetX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = pos - ofs;
        } else {
            pos = obj->posX;
            ofs = offsetX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = pos + ofs;
        }
        pos = obj->posY;
        ofs = pt.y;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = pos + ofs;
        pos = obj->posZ;
        ofs = pt.z;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = pos + ofs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, partCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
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
    struct Point1Local pt;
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
    u32 *pmodel;
    s32 pieceX;
    s32 base;
    s32 ofs;

    state = obj->data;
    zoomVel = *state++;
    scale = *state++;
    angle = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 1; i++) {
        pieceX = *state++;
        pt.x = pieceX;
        pt.y = *state++;
        pt.z = *state++;
        /* flags bit 7: mirrored in x */
        if (obj->flags & 0x80) {
            base = obj->posX;
            ofs = pieceX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base - ofs;
        } else {
            base = obj->posX;
            ofs = pieceX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base + ofs;
        }
        base = obj->posY;
        ofs = pt.y;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = base + ofs;
        base = obj->posZ;
        ofs = pt.z;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = base + ofs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    scale += zoomVel;
    angle += 2;
    rec->unk4 = scale;
    rec->unk6 = scale;
    if (obj->flags & 0x80) {
        rec->unkC = (-angle) << 8;
    } else {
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
    struct Point1Local pt;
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
    u32 *pmodel;
    s32 offX;
    s32 base;
    s32 ofs;

    state = obj->data;
    scaleSpeed = *state++;
    scale = *state++;
    angle = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 1; i++) {
        offX = *state++;
        pt.x = offX;
        pt.y = *state++;
        pt.z = *state++;
        /* flags bit 7: mirrored in x */
        if (obj->flags & 0x80) {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base - ofs;
        } else {
            base = obj->posX;
            ofs = offX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base + ofs;
        }
        base = obj->posY;
        ofs = pt.y;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.y = base + ofs;
        base = obj->posZ;
        ofs = pt.z;
        if (ofs < 0) {
            ofs += 0xFF;
        }
        ofs >>= 8;
        pt.z = base + ofs;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    scale += scaleSpeed;
    angle += -4;
    rec->unk4 = scale;
    rec->unk6 = scale;
    if (obj->flags & 0x80) {
        rec->unkC = (-angle) << 8;
    } else {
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
    struct Point1Local pt;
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
    u32 *cursor;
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
    pt.model = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.model;
    for (i = 0; i < 8; i++) {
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

        if (obj->flags & 0x80) {
            tmp = obj->posX;
            offs = rx;
            if (offs < 0) {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp - offs;
        } else {
            tmp = obj->posX;
            offs = rx;
            if (offs < 0) {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp + offs;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!cursorSaved) {
            pt.model = gModelCtx->model;
            cursorSaved = 1;
        }
    }
    if (cursorSaved) {
        gModelCtx->model = pt.model;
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
    struct Point1Local pt;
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
    u32 *pmodel;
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
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 8; piece++) {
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
        if (obj->flags & 0x80) {
            t = obj->posX;
            pos = rx;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t - pos;
        } else {
            t = obj->posX;
            pos = rx;
            if (pos < 0) {
                pos += 0xFF;
            }
            pos >>= 8;
            pt.x = t + pos;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pmodel, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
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
    struct Point1Local pt;
    s32 zoom;
    s32 step;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *oamCursor;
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
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    oamCursor = &pt.model;
    for (i = 0; i < 4; i++) {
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
        if (obj->flags & 0x80) {
            tmp = obj->posX;
            offset = rotX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = tmp - offset;
        } else {
            tmp = obj->posX;
            offset = rotX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = tmp + offset;
        }
        pt.y = obj->posY + (pt.y / 0x100);
        pt.z = obj->posZ + (pt.z / 0x100);
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(oamCursor, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }

    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    zoom += step;
    step = (step * 7) / 8;
    rec->unk4 = 0xF0;
    rec->unk6 = 0xF0;
    words = obj->data;
    *(words++) = zoom;
    *words = step;
}
