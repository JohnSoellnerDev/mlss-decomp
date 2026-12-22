/* Points that change height, fall or drift, and turning zoom bursts. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/point1_obj.h"
#include "struct/model_point.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "point1_obj.h"
#include "effect/point_model_height_turn.h"
#include "globals.h"

// Single point drawn with a pulsing zoom (the sprite's width and height scale): obj->data holds the
// zoom and its step, then 1 x/y/z point. Each frame the zoom moves by the step; above 384 the step
// shrinks by 1, and once the step is negative the zoom never drops below 256.
void obj_pulse_zoom_point(struct Point1Obj *obj)
{
    struct ModelPoint l;
    u32 *words;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *pz;
    struct OamNode **cursor;
    s32 *py;
    s32 srcX;
    s32 tmp;
    s32 offs;
    s32 zoom;
    s32 zoomStep;

    words = obj->data;
    zoom = *words++;
    zoomStep = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(l.oam, pieceCount);
    py = &l.y;
    pz = &l.z;
    cursor = &l.oam;
    for (i = 0; i < 1; i++)
    {
        srcX = *words++;
        l.x = srcX;
        l.y = *words++;
        l.z = *words++;
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            l.x = tmp - offs;
        }
        else
        {
            tmp = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            l.x = tmp + offs;
        }
        tmp = obj->posY;
        offs = l.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        l.y = tmp + offs;
        tmp = obj->posZ;
        offs = l.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        l.z = tmp + offs;
        offset_words_camera(&l.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, l.x, l.y, l.z << 14, 0, 0);
        if (!cursorSaved)
        {
            l.oam = gModelCtx->oamCur;
            cursorSaved = 1;
        }
    }
    if (cursorSaved)
    {
        gModelCtx->oamCur = l.oam;
    }
    zoom += zoomStep;
    if (zoom > 384)
    {
        zoomStep--;
    }
    if (zoomStep < 0)
    {
        if (zoom <= 255)
        {
            zoom = 0x100;
        }
    }
    rec->unk4 = zoom;
    rec->unk6 = zoom;
    words = obj->data;
    *words++ = zoom;
    *words = zoomStep;
}

// Single point drawn with a growing zoom (the sprite's width and height scale): obj->data holds the
// zoom, then 1 x/y/z point (8.8 fixed, x mirrored when flags bit 7 is set). Each frame the zoom
// grows by 0x40.
void obj_grow_zoom_point(struct Point1Obj *obj)
{
    struct ModelPoint l;
    u32 *words;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 tmp;
    s32 offs;
    s32 zoom;

    words = obj->data;
    zoom = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(l.oam, pieceCount);
    py = &l.y;
    pz = &l.z;
    cursor = &l.oam;
    for (i = 0; i < 1; i++)
    {
        srcX = *words++;
        l.x = srcX;
        l.y = *words++;
        l.z = *words++;
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            l.x = tmp - offs;
        }
        else
        {
            tmp = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            l.x = tmp + offs;
        }
        tmp = obj->posY;
        offs = l.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        l.y = tmp + offs;
        tmp = obj->posZ;
        offs = l.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        l.z = tmp + offs;
        offset_words_camera(&l.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, l.x, l.y, l.z << 14, 0, 0);
        if (!cursorSaved)
        {
            l.oam = gModelCtx->oamCur;
            cursorSaved = 1;
        }
    }
    if (cursorSaved)
    {
        gModelCtx->oamCur = l.oam;
    }
    zoom += 0x40;
    rec->unk4 = zoom;
    rec->unk6 = zoom;
    words = obj->data;
    *words = zoom;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 7/8 each
   frame), tipped over a quarter turn (64/256) around the x axis and then turned an eighth of a turn
   (32/256) around the z axis; state is 2 words in obj->data (scale, scale speed). */
void obj_turn_zoom4_5830(struct Point1Obj *obj)
{
    s16 *cosines;
    s16 *sines;
    s16 *cosTip;
    s16 *sinTip;
    s16 *cosTurn;
    s16 *sinTurn;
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
    s32 rx;
    s32 ry;
    s32 rz;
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
        /* tip over a quarter turn around the x axis */
        t = sy;
        cosines = gCosineTable;
        cosTip = cosines + 64;
        t = t * (*cosTip / 0x40);
        sines = gSineTable;
        sinTip = sines + 64;
        ry = (t - (*sinTip / 0x40) * sz) / 0x100;
        pt.y = ry;
        rz = (sz * (*cosTip / 0x40) + (*sinTip / 0x40) * sy) / 0x100;
        pt.z = rz;
        /* turn an eighth of a turn around the z axis */
        t = sx;
        cosTurn = cosines + 32;
        t = t * (*cosTurn / 0x40);
        sinTurn = sines + 32;
        rx = (t - (*sinTurn / 0x40) * ry) / 0x100;
        pt.x = rx;
        pt.y = (ry * (*cosTurn / 0x40) + (*sinTurn / 0x40) * sx) / 0x100;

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
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

// Single point whose height (8.8 fixed, negative is up) changes by a constant speed each frame,
// drawn at a fixed scale of 0x60 x 0xC0.
void obj_drift_y_60c0(struct Point1Obj *obj)
{
    struct ModelPoint l;
    s32 *words;
    s32 height;
    s32 speed;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 i;
    s32 srcX;
    s32 srcY;
    s32 tmp;
    s32 offs;

    words = obj->data;
    height = *words++;
    speed = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b(l.oam, pieceCount);
    py = &l.y;
    pz = &l.z;
    cursor = &l.oam;
    for (i = 0; i < 1; i++)
    {
        srcX = *words++;
        l.x = srcX;
        srcY = *words++;
        l.y = srcY;
        l.z = *words++;
        l.y = srcY + height;
        if (obj->flags & 0x80)
        {
            tmp = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            l.x = tmp - offs;
        }
        else
        {
            tmp = obj->posX;
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            l.x = tmp + offs;
        }
        tmp = obj->posY;
        offs = l.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        l.y = tmp + offs;
        tmp = obj->posZ;
        offs = l.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        l.z = tmp + offs;
        offset_words_camera(&l.x, py, pz, 0);
        oam_place_points(cursor, pieceCount, l.x, l.y, l.z << 14, 0, 0);
        if (!cursorSaved)
        {
            l.oam = gModelCtx->oamCur;
            cursorSaved = 1;
        }
    }
    if (cursorSaved)
    {
        gModelCtx->oamCur = l.oam;
    }
    height += speed;
    rec->unk4 = 96;
    rec->unk6 = 192;
    words = obj->data;
    *words++ = height;
    *words = speed;
}

/*
 * Effect update: draws 1 piece at its offset from obj->data, raised by a height that grows by a
 * constant velocity every frame (mirrored in x if obj->flags bit 7 is set), at scale 0x30 x 0x60.
 * obj->data: height, velocity, then the piece's x, y, z (8.8). Like obj_drift_y_60c0.
 */
void obj_drift_y_3060(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 *state;
    s32 height;
    s32 velocity;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 i;
    s32 offX;
    s32 offY;
    s32 base;
    s32 ofs;

    state = obj->data;
    height = *state++;
    velocity = *state++;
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
        offY = *state++;
        pt.y = offY;
        pt.z = *state++;
        pt.y = offY + height;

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
    height += velocity;
    rec->unk4 = 48; /* scale x */
    rec->unk6 = 96; /* scale y */
    state = obj->data;
    *state++ = height;
    *state = velocity;
}

// Effect update (same as obj_drift_y_60c0 with the sprite scale 0x18 x 0x30): draws one sprite piece at the
// object's position plus its 8.8 offset (x mirrored when flag 0x80 is set) raised by a drift that grows by a
// constant speed each frame. State in obj->data: the drift, its speed, then the piece's x, y, z.
void obj_drift_y_1830(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 *state;
    s32 drift;
    s32 driftSpeed;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 piece;
    s32 offsetX;
    s32 offsetY;
    s32 base;
    s32 offset;

    state = obj->data;
    drift = *state++;
    driftSpeed = *state++;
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
        offsetY = *state++;
        pt.y = offsetY;
        pt.z = *state++;
        pt.y = offsetY + drift;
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
    drift += driftSpeed;
    rec->unk4 = 24;
    rec->unk6 = 48;
    state = obj->data;
    *state++ = drift;
    *state = driftSpeed;
}

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object
 * (mirrored in X when flag 0x80 is set), pushed down by a fall distance whose
 * speed grows by a gravity of 0x40 each frame; scaled to 0x60 x 0xC0. State in
 * obj->data: fall distance, fall speed, then the sprite's offset (x, y, z).
 */
void obj_fall_y_60c0(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 *state;
    s32 fall;
    s32 fallSpeed;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 i;
    s32 offX;
    s32 offY;
    s32 base;
    s32 ofs;

    state = obj->data;
    fall = *state++;
    fallSpeed = *state++;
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
        offY = *state++;
        pt.y = offY;
        pt.z = *state++;
        pt.y = offY + fall;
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
    fall += fallSpeed;
    fallSpeed += 0x40;
    rec->unk4 = 96;
    rec->unk6 = 192;
    state = obj->data;
    *state++ = fall;
    *state = fallSpeed;
}

/*
 * Effect update, as obj_fall_y_60c0 but scaled to 0x30 x 0x60: draws one sprite at its 8.8
 * fixed-point offset from the object (mirrored in X when flag 0x80 is set), pushed down by a fall
 * distance whose speed grows by a gravity of 0x40 each frame. State in obj->data: fall distance,
 * fall speed, then the sprite's offset (x, y, z).
 */
void obj_fall_y_3060(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 *state;
    s32 fall;
    s32 fallSpeed;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 i;
    s32 offX;
    s32 offY;
    s32 base;
    s32 ofs;

    state = obj->data;
    fall = *state++;
    fallSpeed = *state++;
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
        offY = *state++;
        pt.y = offY;
        pt.z = *state++;
        pt.y = offY + fall;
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
    fall += fallSpeed;
    fallSpeed += 0x40;
    rec->unk4 = 48;
    rec->unk6 = 96;
    state = obj->data;
    *state++ = fall;
    *state = fallSpeed;
}

/*
 * Effect update (same as obj_fall_y_60c0, scaled to 0x18 x 0x30): draws one
 * sprite at its 8.8 fixed-point offset from the object, pushed down by a fall
 * distance whose speed grows by a gravity of 0x40 each frame. State in
 * obj->data: fall distance, fall speed, then the sprite's offset (x, y, z).
 */
void obj_fall_y_1830(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 *state;
    s32 fall;
    s32 fallSpeed;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 i;
    s32 offX;
    s32 offY;
    s32 base;
    s32 ofs;

    state = obj->data;
    fall = *state++;
    fallSpeed = *state++;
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
        offY = *state++;
        pt.y = offY;
        pt.z = *state++;
        pt.y = offY + fall;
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
    fall += fallSpeed;
    fallSpeed += 0x40;
    rec->unk4 = 24;
    rec->unk6 = 48;
    state = obj->data;
    *state++ = fall;
    *state = fallSpeed;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis, with the sprites drawn at double size; state
   is 2 words in obj->data (scale, scale speed), followed by each piece's offset (x, y, z). */
void obj_tilt_zoom8_6128(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 *state;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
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
    for (piece = 0; piece < 8; piece++)
    {
        srcX = *state++;
        pt.x = srcX;
        srcY = *state++;
        pt.y = srcY;
        srcZ = *state++;
        pt.z = srcZ;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (srcY * scale) / 0x100;
        pt.y = sy;
        sz = (srcZ * scale) / 0x100;
        pt.z = sz;
        /* tip over a quarter turn around the x axis */
        t = sy;
        t = t * (gCosineTable[64] / 0x40);
        ry = (t - (gSineTable[64] / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * sy)) / 0x100;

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
    scaleSpeed = (scaleSpeed * 8 - scaleSpeed) / 8;
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis and then turned an eighth (32/256) in the
   screen plane, with the sprites drawn at double size; state is 2 words in obj->data (scale, scale
   speed), followed by each piece's offset (x, y, z). */
void obj_turn_zoom4_6310(struct Point1Obj *obj)
{
    s16 *cosTable;
    s16 *sinTable;
    s16 *cosTip;
    s16 *sinTip;
    s16 *cosTurn;
    s16 *sinTurn;
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    u32 *state;
    struct PartObj *rec;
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
    s32 rx;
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
        /* tip over a quarter turn around the x axis */
        t = sy;
        cosTable = gCosineTable;
        cosTip = cosTable + 64;
        t = t * (*cosTip / 0x40);
        sinTable = gSineTable;
        sinTip = sinTable + 64;
        ry = (t - (*sinTip / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (*cosTip / 0x40)) + ((*sinTip / 0x40) * sy)) / 0x100;
        /* turn an eighth in the screen plane */
        t = sx;
        cosTurn = cosTable + 32;
        t = t * (*cosTurn / 0x40);
        sinTurn = sinTable + 32;
        rx = (t - (*sinTurn / 0x40) * ry) / 0x100;
        pt.x = rx;
        pt.y = ((ry * (*cosTurn / 0x40)) + ((*sinTurn / 0x40) * sx)) / 0x100;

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
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis, with the sprites drawn at double size; state
   is 2 words in obj->data (scale, scale speed), followed by each piece's offset (x, y, z). */
void obj_tilt_zoom8_6560(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 *state;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 srcX;
    s32 srcY;
    s32 srcZ;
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
    for (piece = 0; piece < 8; piece++)
    {
        srcX = *state++;
        pt.x = srcX;
        srcY = *state++;
        pt.y = srcY;
        srcZ = *state++;
        pt.z = srcZ;
        sx = (srcX * scale) / 0x100;
        pt.x = sx;
        sy = (srcY * scale) / 0x100;
        pt.y = sy;
        sz = (srcZ * scale) / 0x100;
        pt.z = sz;
        /* tip over a quarter turn around the x axis */
        t = sy;
        t = t * (gCosineTable[64] / 0x40);
        ry = (t - (gSineTable[64] / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * sy)) / 0x100;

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
    scaleSpeed = (scaleSpeed * 7) / 8;
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}

/* Effect update: draws 4 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped a quarter turn (64/256) around the x axis and then an eighth turn (32/256) around the
   z axis, with sprites at double size; state is 2 words in obj->data (scale, scale speed). */
void obj_turn_zoom4_6748(struct Point1Obj *obj)
{
    s16 *cosTable;
    s16 *sinTable;
    s16 *cosp;
    s16 *sinp;
    s16 *cosp2;
    s16 *sinp2;
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    u32 *state;
    struct PartObj *rec;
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
    s32 rx;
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
        /* tip over a quarter turn around the x axis */
        t = sy;
        cosTable = gCosineTable;
        cosp = cosTable + 64;
        t = t * (*cosp / 0x40);
        sinTable = gSineTable;
        sinp = sinTable + 64;
        ry = (t - (*sinp / 0x40) * sz) / 0x100;
        pt.y = ry;
        pt.z = ((sz * (*cosp / 0x40)) + ((*sinp / 0x40) * sy)) / 0x100;
        /* then an eighth turn around the z axis */
        t = sx;
        cosp2 = cosTable + 32;
        t = t * (*cosp2 / 0x40);
        sinp2 = sinTable + 32;
        rx = (t - (*sinp2 / 0x40) * ry) / 0x100;
        pt.x = rx;
        pt.y = ((ry * (*cosp2 / 0x40)) + ((*sinp2 / 0x40) * sx)) / 0x100;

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
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = obj->data;
    *state++ = scale;
    *state = scaleSpeed;
}
