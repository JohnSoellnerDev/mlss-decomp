/* Basic point and model effect updates, and the large block of spawn functions for the point-model
 * effects. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/point1_obj.h"
#include "struct/model_point.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"
#include "system/ram_routines.h"
#include "effect/particle_points.h"
#include "effect/point_model_basic.h"
#include "effect/point_model_bounce_rise.h"
#include "effect/point_model_drift_grow.h"
#include "effect/point_model_drift_hop.h"
#include "effect/point_model_glide_sink.h"
#include "effect/point_model_height_turn.h"
#include "effect/point_model_jump_spring.h"
#include "effect/point_model_quarter_turn.h"
#include "effect/point_model_spring_bounce.h"
#include "effect/point_model_swing_spin.h"
#include "effect/point_model_accel_tilt.h"
#include "effect/point_model_bounce_turn.h"
#include "effect/point_model_drift_fixed.h"
#include "effect/point_model_shrink_oam.h"
#include "effect/point_model_tilt_zoom.h"
#include "effect/point_model_zoom_accel.h"
#include "effect/point_model_zoom_fall.h"
#include "globals.h"

/* Draws a five-point model that spins and zooms: each point is scaled by zoom, turned by yaw
   and then tilted by a fixed angle, moved to the object's position and placed as an OAM point.
   The spin state (zoom, yaw, offset) is then advanced and written back to obj->data. */
void obj_spin_model5(struct Point1Obj *obj)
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
    s32 offY;
    s32 offVel;
    u32 *cursor;
    u32 attr;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 baseX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 yawZ;
    s32 yawX;
    s32 tiltY;
    s32 tiltZ;
    s32 t;
    s32 pos;

    cursor = obj->data;
    zoom = *cursor++;
    zoomVel = *cursor++;
    yaw = *cursor++;
    offY = *cursor++;
    offVel = *cursor++;
    rec = obj->rec;
    pt.oam = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.oam;
    for (i = 0; i < 5; i++)
    {
        baseX = *cursor++;
        pt.x = baseX;
        pt.y = *cursor++;
        pt.z = *cursor++;
        scaledX = (baseX * zoom) / 0x100;
        pt.x = scaledX;
        scaledY = (pt.y * zoom) / 0x100;
        pt.y = scaledY;
        scaledZ = (pt.z * zoom) / 0x100;
        pt.z = scaledZ;
        tiltY = scaledZ;
        cosYaw = &gCosineTable[yaw & 0xFF];
        tiltY = tiltY * (*cosYaw / 0x40);
        sinYaw = &gSineTable[yaw & 0xFF];
        yawZ = (tiltY - (*sinYaw / 0x40) * scaledX) / 0x100;
        pt.z = yawZ;
        yawX = ((scaledX * (*cosYaw / 0x40)) + ((*sinYaw / 0x40) * scaledZ)) / 0x100;
        pt.x = yawX;
        t = scaledY;
        cosTilt = &gCosineTable[12];
        t = t * (*cosTilt / 0x40);
        sinTilt = &gSineTable[12];
        tiltY = (t - (*sinTilt / 0x40) * yawZ) / 0x100;
        pt.y = tiltY;
        tiltZ = ((yawZ * (*cosTilt / 0x40)) + ((*sinTilt / 0x40) * scaledY)) / 0x100;
        pt.z = tiltZ;
        pt.y = tiltY + offY;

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
    zoom += zoomVel;
    yaw += 8;
    offY -= offVel;
    cursor = obj->data;
    *cursor++ = zoom;
    *cursor++ = zoomVel;
    *cursor++ = yaw;
    *cursor++ = offY;
    *cursor = offVel;
}

/*
 * Effect update: draws 1 piece that falls. Its y offset grows by the y speed, which grows by
 * 0x40 every frame (gravity); its x offset grows by the x speed. Flags bit 7 mirrors it in x, and
 * the record's y scale is set to 0xFF00 (flipped). State is 4 words in obj->data (y offset,
 * y speed, x offset, x speed), then 3 words (x, y, z) for the piece.
 */
void obj_fall_point(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    s32 velX;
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
    s32 offY;
    s32 velY;
    s32 offX;

    state = obj->data;
    offY = *state++;
    velY = *state++;
    offX = *state++;
    velX = *state++;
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
        pt.y += offY;
        pieceX += offX;
        pt.x = pieceX;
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
    offY += velY;
    velY += 0x40;
    offX += velX;
    rec->unk6 = 0xFF00;
    state = obj->data;
    *state++ = offY;
    *state++ = velY;
    *state++ = offX;
    *state = velX;
}

/*
 * Effect update, a copy of obj_fall_point for another effect: draws 1 piece that falls. Its y
 * offset grows by the y speed, which grows by 0x40 every frame (gravity); its x offset grows by
 * the x speed. Flags bit 7 mirrors it in x, and the record's y scale is set to 0xFF00 (flipped).
 * State is 4 words in obj->data (y offset, y speed, x offset, x speed), then 3 words (x, y, z)
 * for the piece.
 */
void obj_fall_point_b(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    s32 velX;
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
    s32 offY;
    s32 velY;
    s32 offX;

    state = obj->data;
    offY = *state++;
    velY = *state++;
    offX = *state++;
    velX = *state++;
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
        pt.y += offY;
        pieceX += offX;
        pt.x = pieceX;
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
    offY += velY;
    velY += 0x40;
    offX += velX;
    rec->unk6 = 0xFF00;
    state = obj->data;
    *state++ = offY;
    *state++ = velY;
    *state++ = offX;
    *state = velX;
}

// One point that flies off, falls (gravity 0x40 per frame) and bounces while it spins 16/256 of a
// turn per frame (the other way when mirrored by flags bit 7). On each landing (yOff > 0) its x speed
// halves and it bounces back up at bounceSpeed pixels per frame, which loses 1 per bounce until 0.
// State in obj->data: xOff, xVel, yOff, yVel, bounceSpeed (negative = up), angle, then the offset (x, y, z).
void obj_bounce_point(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    s32 xOff;
    s32 xVel;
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
    s32 yOff;
    s32 yVel;
    s32 bounceSpeed;

    state = obj->data;
    xOff = *state++;
    xVel = *state++;
    yOff = *state++;
    yVel = *state++;
    bounceSpeed = *state++;
    angle = *state++;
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
        srcX += xOff;
        pt.x = srcX;
        pt.y += yOff;
        /* 8.8 offsets to whole pixels around the object; bit 7: mirrored in x */
        if (obj->flags & 0x80)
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
    xOff += xVel;
    yOff += yVel;
    yVel += 0x40;
    if (yOff > 0)
    {
        /* landed: bounce */
        xVel = xVel / 2;
        yOff = 0;
        bounceSpeed++;
        if (bounceSpeed > 0)
        {
            bounceSpeed = 0;
        }
        yVel = bounceSpeed << 8;
    }
    angle += 0x10;
    if (obj->flags & 0x80)
    {
        rec->unkC = (-angle) << 8;
    }
    else
    {
        rec->unkC = angle << 8;
    }
    state = obj->data;
    *state++ = xOff;
    *state++ = xVel;
    *state++ = yOff;
    *state++ = yVel;
    *state++ = bounceSpeed;
    *state = angle;
}

/*
 * Draws one point of a sprite that grows flattened: obj->data holds the sprite's scale (8.8) and one
 * x/y/z point (24.8 fixed point), placed on screen like its neighbours (mirrored when flipped, offset
 * by the object's position, through the camera). The scale then grows by 0x20 per frame and goes to
 * the record as x scale, with the y scale 0xC0 below it.
 */
void obj_slide_point(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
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
    s32 scale;

    data = obj->data;
    scale = *data++;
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
    scale += 0x20;
    rec->unk4 = scale;
    rec->unk6 = scale - 0xC0;
    data = obj->data;
    *data = scale;
}

// Spawns a point-model object. Parameters 5 to 13 are passed on the stack as one block.

extern const u8 gSpawnStartGrowPoint1[];
extern const u8 gSpawnStartPulseModel6[];
extern const u8 gSpawnStartTilt45Model4[];
extern const u8 gSpawnStartPulseModel8[];
extern const u8 gSpawnStartSpinModel10[];
extern const u8 gSpawnStartRisePoint[];
extern const u8 gSpawnStartSpinModel6[];

// Places the one point in the object's data (an 8.8 offset, mirrored when the object is flipped) at
// the object's position, through the camera, and draws the sprite at half size (scale 0x80).
void obj_fixed_point(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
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
    rec->unk4 = 0x80;
    rec->unk6 = 0x80;
}

// Same code as obj_fixed_point: draws one point at the object's position plus the (x, y, z) offset
// in obj->data (8.8 fixed point, x mirrored when flags bit 7 is set), then sets the record's sprite
// scale (unk4 / unk6) to half size (0x80).
void obj_fixed_point_b(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    struct PartObj *rec;
    u32 drawFlags;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pModel;
    s32 offsetX;
    s32 pos;
    s32 whole;

    data = obj->data;
    rec = obj->rec;
    pt.oam = rec->model;
    drawFlags = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, drawFlags);
    py = &pt.y;
    pz = &pt.z;
    pModel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            whole = offsetX;
            if (whole < 0)
            {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = pos - whole;
        }
        else
        {
            pos = obj->posX;
            whole = offsetX;
            if (whole < 0)
            {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = pos + whole;
        }
        pos = obj->posY;
        whole = pt.y;
        if (whole < 0)
        {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.y = pos + whole;
        pos = obj->posZ;
        whole = pt.z;
        if (whole < 0)
        {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.z = pos + whole;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pModel, drawFlags, pt.x, pt.y, pt.z << 14, 0, 0);
        /* keep the model context as the first point left it */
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
    rec->unk4 = 0x80;
    rec->unk6 = 0x80;
}

// Draws the one point in the object's data (an 8.8 (x, y, z) offset, x mirrored when flags bit 7
// is set) at the object's position, through the camera. Unlike obj_fixed_point it leaves the
// record's sprite scale alone.
void obj_place_point(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    struct PartObj *rec;
    u32 pieceCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pModel;
    s32 offsetX;
    s32 pos;
    s32 whole;

    data = obj->data;
    rec = obj->rec;
    pt.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    pModel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            whole = offsetX;
            if (whole < 0)
            {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = pos - whole;
        }
        else
        {
            pos = obj->posX;
            whole = offsetX;
            if (whole < 0)
            {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = pos + whole;
        }
        pos = obj->posY;
        whole = pt.y;
        if (whole < 0)
        {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.y = pos + whole;
        pos = obj->posZ;
        whole = pt.z;
        if (whole < 0)
        {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.z = pos + whole;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pModel, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        /* keep the model context as the first point left it */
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

// Same code as obj_place_point: draws the one point in the object's data (an 8.8 (x, y, z) offset,
// x mirrored when flags bit 7 is set) at the object's position, through the camera.
void obj_place_point_b(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    struct PartObj *rec;
    u32 pieceCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pModel;
    s32 offsetX;
    s32 pos;
    s32 whole;

    data = obj->data;
    rec = obj->rec;
    pt.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    pModel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            whole = offsetX;
            if (whole < 0)
            {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = pos - whole;
        }
        else
        {
            pos = obj->posX;
            whole = offsetX;
            if (whole < 0)
            {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = pos + whole;
        }
        pos = obj->posY;
        whole = pt.y;
        if (whole < 0)
        {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.y = pos + whole;
        pos = obj->posZ;
        whole = pt.z;
        if (whole < 0)
        {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.z = pos + whole;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pModel, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        /* keep the model context as the first point left it */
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

// Same code as obj_place_point: draws the one point in the object's data (an 8.8 (x, y, z) offset,
// x mirrored when flags bit 7 is set) at the object's position, through the camera.
void obj_place_point_c(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
    struct PartObj *rec;
    u32 pieceCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pModel;
    s32 offsetX;
    s32 pos;
    s32 whole;

    data = obj->data;
    rec = obj->rec;
    pt.oam = rec->model;
    pieceCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    pModel = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        offsetX = *data++;
        pt.x = offsetX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            whole = offsetX;
            if (whole < 0)
            {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = pos - whole;
        }
        else
        {
            pos = obj->posX;
            whole = offsetX;
            if (whole < 0)
            {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = pos + whole;
        }
        pos = obj->posY;
        whole = pt.y;
        if (whole < 0)
        {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.y = pos + whole;
        pos = obj->posZ;
        whole = pt.z;
        if (whole < 0)
        {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.z = pos + whole;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(pModel, pieceCount, pt.x, pt.y, pt.z << 14, 0, 0);
        /* keep the model context as the first point left it */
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
 * Draws 1 sprite that falls to the floor. obj->data holds a y offset and a y speed, then one x/y/z
 * point (8.8 fixed). The point is lifted by the offset, mirrored when the object is flipped, offset
 * by the object's position and placed on screen through the camera. Each frame the offset moves by
 * the speed and stops at 0 (the floor), and the speed grows by the gravity 0x40.
 */
void obj_fall_floor_point(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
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
    s32 fallY;
    s32 fallSpeed;

    data = obj->data;
    fallY = *data++;
    fallSpeed = *data++;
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
        pt.y += fallY;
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
    fallY += fallSpeed;
    if (fallY > 0)
    {
        fallY = 0;
    }
    fallSpeed += 0x40;
    data = obj->data;
    *data++ = fallY;
    *data = fallSpeed;
}

// One point that bounces: x and y move by their velocities (gravity 0x20), the floor at y = -0x800
// starts a new bounce with speed bounce * 0x100 (bounce rises to 0), and the angle (rec->unkC)
// turns by 6 per frame. The state is written back to the object's data.
void obj_bounce_point_b(struct Point1Obj *obj)
{
    struct ModelPoint l;
    s32 xOff;
    s32 velX;
    s32 angle;
    struct PartObj *rec;
    u32 modelSaved;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    u32 *words;
    u32 h;
    s32 i;
    s32 x;
    s32 pos;
    s32 t;
    s32 yOff;
    s32 velY;
    s32 bounce;

    words = obj->data;
    xOff = *words++;
    velX = *words++;
    yOff = *words++;
    velY = *words++;
    bounce = *words++;
    angle = *words++;
    rec = obj->rec;
    l.oam = rec->model;
    h = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(l.oam, h);
    py = &l.y;
    pz = &l.z;
    pmodel = &l.oam;
    for (i = 0; i < 1; i++)
    {
        /* the point's own offset (8.8 fixed point), mirrored when the object faces left */
        x = *words++;
        l.x = x;
        l.y = *words++;
        l.z = *words++;
        x += xOff;
        l.x = x;
        l.y += yOff;
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            t = x;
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
            t = x;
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
        offset_words_camera(&l.x, py, pz, 0);
        oam_place_points(pmodel, h, l.x, l.y, l.z << 14, 0, 0);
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
    xOff += velX;
    yOff += velY;
    velY += 0x20;
    if (yOff > -0x800)
    {
        /* hit the floor: bounce */
        yOff = -0x800;
        bounce++;
        if (bounce > 0)
        {
            bounce = 0;
        }
        velY = bounce << 8;
    }
    angle += 6;
    if (obj->flags & 0x80)
    {
        rec->unkC = (-angle) << 8;
    }
    else
    {
        rec->unkC = angle << 8;
    }
    words = obj->data;
    *words++ = xOff;
    *words++ = velX;
    *words++ = yOff;
    *words++ = velY;
    *words++ = bounce;
    *words = angle;
}

/* Effect update: draws 6 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis, with the sprites drawn at double size; state
   is 2 words in obj->data (scale, scale speed), followed by each piece's offset (x, y, z). */
void obj_pulse_model6_b(struct Point1Obj *obj)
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
    for (piece = 0; piece < 6; piece++)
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

/*
 * Draws 6 sprites that spread out, spin and grow. obj->data holds a scale, its growth per frame,
 * a turn angle (256 to a turn) and the sprites' size, then 6 x/y/z points. Each point is scaled by
 * scale/256, turned about the vertical axis, tipped a quarter turn about the x axis, mirrored when
 * the object is flipped, offset by the object's position and placed on screen through the camera.
 * Each frame the scale grows, the angle turns back by 3 and the size (rec->unk4/unk6, the sprite's
 * scale) grows by 8 up to 0x200.
 */
void obj_spin_model6(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleStep;
    s32 angle;
    s32 size;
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
    s32 rx;
    s32 rz;
    s32 tmp;
    s32 offs;

    data = obj->data;
    scale = *data++;
    scaleStep = *data++;
    angle = *data++;
    size = *data++;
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
        cosEntry = &gCosineTable[angle & 0xFF];
        rz = rz * (*cosEntry / 0x40);
        sinEntry = &gSineTable[angle & 0xFF];
        rz = (rz - (*sinEntry / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosEntry / 0x40) + (*sinEntry / 0x40) * sz) / 0x100;
        pt.x = rx;

        /* tip a quarter turn about the x axis */
        tmp = sy;
        tmp = tmp * (gCosineTable[64] / 0x40);
        pt.y = (tmp - (gSineTable[64] / 0x40) * rz) / 0x100;
        pt.z = ((rz * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * sy)) / 0x100;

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
    scale += scaleStep;
    angle -= 3;
    size += 8;
    if (size > 0x200)
    {
        size = 0x200;
    }
    rec->unk4 = size;
    rec->unk6 = size;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleStep;
    *data++ = angle;
    *data = size;
}

// Draws 1 sprite at its point that pops in: obj->data holds the sprite's scale (8.8) and its
// growth per frame, then 1 x/y/z point. The scale grows by the rate; past 1.5 (0x180) the rate
// drops by 1 a frame, so it overshoots and shrinks back, and once shrinking it stops at 1:1
// (0x100). The scale goes to the record's x and y scale.
void obj_rise_point(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *data;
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
    s32 scale;
    s32 growth;

    data = obj->data;
    scale = *data++;
    growth = *data++;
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
            tmp = obj->posX;
            offs = srcX;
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
            offs = srcX;
            if (offs < 0)
            {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = tmp + offs;
        }
        tmp = obj->posY;
        offs = pt.y;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.y = tmp + offs;
        tmp = obj->posZ;
        offs = pt.z;
        if (offs < 0)
        {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.z = tmp + offs;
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
    scale += growth;
    if (scale > 0x180)
    {
        growth--;
    }
    if (growth < 0)
    {
        if (scale <= 0xFF)
        {
            scale = 0x100;
        }
    }
    rec->unk4 = scale;
    rec->unk6 = scale;
    data = obj->data;
    *data++ = scale;
    *data = growth;
}

/* Effect update: draws 10 pieces that spread out at a steady speed (scale grows by the same step
   every frame), spin around the vertical axis (2/256 a frame) and are tilted by the fixed angle
   12/256 around the x axis; state is 3 words in obj->data (scale, scale speed, spin). */
void obj_spin_model10(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    struct PartObj *rec;
    u32 *state;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s16 *cosines;
    s16 *cosp;
    s16 *sinp;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 rz;
    s32 spinIdx;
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
    for (piece = 0; piece < 10; piece++)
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
        cosines = gCosineTable;
        spinIdx = spin & 0xFF;
        cosp = cosines + spinIdx;
        rz = rz * (*cosp / 0x40);
        sinp = &gSineTable[spinIdx];
        rz = (rz - (*sinp / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosp / 0x40) + (*sinp / 0x40) * sz) / 0x100;
        pt.x = rx;
        /* tilt around the x axis */
        t = sy;
        t = t * (gCosineTable[12] / 0x40);
        pt.y = (t - (gSineTable[12] / 0x40) * rz) / 0x100;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * sy)) / 0x100;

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
    spin += 2;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state = spin;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped a quarter turn (64/256) around the x axis, with sprites at double size; state is 2 words in
   obj->data (scale, scale speed). */
void obj_pulse_model8(struct Point1Obj *obj)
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
void obj_tilt45_model4(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s16 *cosTable;
    s16 *sinTable;
    s16 *cosp;
    s16 *sinp;
    s16 *cosp2;
    s16 *sinp2;
    s32 sx;
    s32 scale;
    s32 scaleSpeed;
    struct PartObj *rec;
    u32 *state;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 srcX;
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

/* Effect update: draws 6 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   tipped over a quarter turn (64/256) around the x axis, with the sprites drawn at double size; state
   is 2 words in obj->data (scale, scale speed), followed by each piece's offset (x, y, z). */
void obj_pulse_model6(struct Point1Obj *obj)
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
    for (piece = 0; piece < 6; piece++)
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

/* One point that spins while it shrinks: obj->data holds the rotation angle (1/256 turns) and the
 * x/y scale (8.8), then the point's 3 offset words. Every frame the angle grows by 0x10 and the
 * scale drops by 8; flag bit 7 (mirrored) turns the rotation and the x offset the other way. */
void obj_grow_point1(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    struct PartObj *rec;
    u32 rows;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 x;
    s32 pos;
    s32 ofs;
    s32 angle;
    s32 scale;

    state = obj->data;
    angle = *state++;
    scale = *state++;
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
        x = *state++;
        pt.x = x;
        pt.y = *state++;
        pt.z = *state++;
        if (obj->flags & 0x80)
        {
            pos = obj->posX;
            ofs = x;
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
            ofs = x;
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
    angle += 0x10;
    if (obj->flags & 0x80)
    {
        rec->unkC = (-angle) << 8;
    }
    else
    {
        rec->unkC = angle << 8;
    }
    scale -= 8;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state++ = angle;
    *state = scale;
}

/* Spawns a growing point effect (1 point, delay 0x20, key 0x4027) at x, y, z with obj_grow_point1 as its
 * step function. flag sets both of the spawned object's flag bits (bit 7 and bit 6). */
void spawn_tbl_6b60(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x20, obj_grow_point1, 0x4027, 0, 0, 1, flag, flag, (u32 *)gSpawnStartGrowPoint1,
                 2);
}

/* Spawns a pulse-model-6 effect at (x, y, z): 6 points, attribute 0x415D, mode 1, start table
 * gSpawnStartPulseModel6. `flag` goes in the first flag slot; the second is 0. */
void spawn_tbl_6b58(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_pulse_model6, 0x415D, 1, 0, 6, flag, 0, (u32 *)gSpawnStartPulseModel6, 2);
}

/* Spawns the tilt-45 point effect (model 4, 4 points) at x, y, z, using the start table
 * gSpawnStartTilt45Model4. */
void spawn_tbl_6b50(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt45_model4, 0x415D, 1, 0, 4, flag, 0, (u32 *)gSpawnStartTilt45Model4, 2);
}

/* Spawns the pulsing 8-point model effect (obj_pulse_model8, start table gSpawnStartPulseModel8) at
 * (x, y, z). flag is passed through as the first flag. */
void spawn_tbl_6b48(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_pulse_model8, 0x415D, 1, 0, 8, flag, 0, (u32 *)gSpawnStartPulseModel8, 2);
}

// Spawns the spin-model-10 point effect at (x, y, z), with 10 points that start from the
// gSpawnStartSpinModel10 table; flag is the first of the two flag arguments.
void spawn_tbl_6b3c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_spin_model10, 0x415B, 5, 0, 0xA, flag, 0, (u32 *)gSpawnStartSpinModel10, 3);
}

/* Spawns the rising-point effect obj_rise_point (1 point, start data gSpawnStartRisePoint) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6b34(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x8D, obj_rise_point, 0x402B, 1, 0, 1, flag, flag, (u32 *)gSpawnStartRisePoint, 2);
}

/* Spawns the spinning-model effect at (x, y, z), type 0x22: its update is obj_spin_model6 (six
 * model pieces that spin), set up from gSpawnStartSpinModel6. flag goes to both flag arguments. */
void spawn_tbl_6b24(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x22, obj_spin_model6, 0x404D, 0, 0, 6, flag, flag, (u32 *)gSpawnStartSpinModel6,
                 4);
}

// Spawns a point-model object. Parameters 5 to 13 are passed on the stack as one block:
// callback, attribute, mode, a zero word, point count, two flag words, start data, count.

extern const u8 gPointModelStartFallAccel00cc[];
extern const u8 gPointModelStartFallAccelFd84[];
extern const u8 gPointModelStartFallAccelFfc0[];
extern const u8 gPointModelStartRecXDrift01d8[];
extern const u8 gPointModelStartRecXDriftFe90[];
extern const u8 gPointModelStartZoomFall60a80[];
extern const u8 gPointModelStartZoomQuarterSpin80d14[];
extern const u8 gPointModelStartZoomQuarterSpin80f78[];
extern const u8 gPointModelStartZoomSpin80308[];
extern const u8 gPointModelStartZoomSpin80578[];
extern const u8 gPointModelStartZoomSpin807fc[];
extern const u8 gSpawnStartBouncePoint[];
extern const u8 gSpawnStartBouncePoint3fb0[];
extern const u8 gSpawnStartBouncePoint40dc[];
extern const u8 gSpawnStartBouncePointB[];
extern const u8 gSpawnStartBouncePointPlain[];
extern const u8 gSpawnStartBounceZoomModel10[];
extern const u8 gSpawnStartBounceZoomPointA[];
extern const u8 gSpawnStartBounceZoomPointB[];
extern const u8 gSpawnStartDampedZoomTurnPoints3d24[];
extern const u8 gSpawnStartFallFloorPoint[];
extern const u8 gSpawnStartJumpZoomTurnPoints1cb8[];
extern const u8 gSpawnStartPulseModel6B[];
extern const u8 gSpawnStartScrollBouncePoint3978[];
extern const u8 gSpawnStartScrollPoint3858[];
extern const u8 gSpawnStartSlidePoint[];
extern const u8 gSpawnStartSpinRiseModel12[];
extern const u8 gSpawnStartSpinRiseModel3A[];
extern const u8 gSpawnStartSpinRiseModel3B[];
extern const u8 gSpawnStartSpinRiseModel3C[];
extern const u8 gSpawnStartSpinRiseModel3Fast[];
extern const u8 gSpawnStartSpringTurnPoints2c50[];
extern const u8 gSpawnStartSpringTurnPoints2eb8[];
extern const u8 gSpawnStartSpringTurnPoints3120[];
extern const u8 gSpawnStartSpringTurnPoints3388[];
extern const u8 gSpawnStartSpringTurnPoints35f0[];
extern const u8 gSpawnStartZoomQuarter101440[];
extern const u8 gSpawnStartZoomQuarterSpin81804[];
extern const u8 gSpawnStartZoomTilt101620[];
extern const u8 gSpawnStartZoomTiltRise811dc[];
extern const u8 gSpawnStartZoomTiltRise81a5c[];
extern const u8 gSpawnStateBounceReverse685c[];
extern const u8 gSpawnStateBounceTurn68cc[];
extern const u8 gSpawnStateDriftY680c[];
extern const u8 gSpawnStateDriftY6814[];
extern const u8 gSpawnStateDriftY681c[];
extern const u8 gSpawnStateDriftY6914[];
extern const u8 gSpawnStateDriftY691c[];
extern const u8 gSpawnStateFallSpinA68e4[];
extern const u8 gSpawnStateFallSpinB68f8[];
extern const u8 gSpawnStateFallY6824[];
extern const u8 gSpawnStateFallY682c[];
extern const u8 gSpawnStateFallY6834[];
extern const u8 gSpawnStateGrowZoom6800[];
extern const u8 gSpawnStatePulseZoom67f8[];
extern const u8 gSpawnStateSlideSpeed690c[];
extern const u8 gSpawnStateSpinHop456890[];
extern const u8 gSpawnStateSpinHop90687c[];
extern const u8 gSpawnStateSpinSwap68a4[];
extern const u8 gSpawnStateSpinTilt6768b8[];
extern const u8 gSpawnStateSwing686c[];
extern const u8 gSpawnStateTiltZoom8683c[];
extern const u8 gSpawnStateTiltZoom8684c[];
extern const u8 gSpawnStateTurnZoom46804[];
extern const u8 gSpawnStateTurnZoom46844[];
extern const u8 gSpawnStateTurnZoom46854[];
extern const u8 gStartObjBounceSpin16Point81d0[];
extern const u8 gStartObjBounceSpin16Point8350[];
extern const u8 gStartObjBounceSpinPoint8050[];
extern const u8 gStartObjBounceXPoint8c50[];
extern const u8 gStartObjBounceXPoint8da4[];
extern const u8 gStartObjDriftGrow9664[];
extern const u8 gStartObjDriftPoint9190[];
extern const u8 gStartObjDriftShrink9050[];
extern const u8 gStartObjDriftSpinLateShrink97a4[];
extern const u8 gStartObjDriftSpinShrink84d0[];
extern const u8 gStartObjDriftYKeep7f40[];
extern const u8 gStartObjFallPoint[];
extern const u8 gStartObjFallPointB[];
extern const u8 gStartObjFallXSpinPoint8ef8[];
extern const u8 gStartObjGrowSpinShrink9924[];
extern const u8 gStartObjShrinkYOffset588f0[];
extern const u8 gStartObjShrinkYOffset58a10[];
extern const u8 gStartObjShrinkYOffset58b30[];
extern const u8 gStartObjSpinModel5[];
extern const u8 gStartObjSpinZoom5863c[];
extern const u8 gStartObjSpinZoom59f20[];
extern const u8 gStartObjZoomSpin69a84[];
extern const u8 gStartObjZoomSpin69cc8[];
extern const u8 gStartObjZoomTiltModel292b4[];
extern const u8 gStartObjZoomTiltModel2948c[];
extern const u8 gSpawnStartRiseTurnPoints1f4c[];
extern const u8 gSpawnStartGrowSpinPoints2180[];
extern const u8 gSpawnStartGrowSpinPoints2428[];
extern const u8 gSpawnStartGrowSpinPoints26d0[];
extern const u8 gSpawnStartGrowSpinPoints2980[];
extern const u8 gSpawnStartGrowTurnPoints3ac0[];
extern const u8 gSpawnStartGrowSpinPointA1d4[];

/* Spawns the pulse effect at x, y, z, with the start table gSpawnStartPulseModel6B (2 entries). flag is
 * passed as the first flag argument of fx_obj_spawn. */
void spawn_tbl_6b1c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_pulse_model6_b, 0x4159, 1, 0, 6, flag, 0, (u32 *)gSpawnStartPulseModel6B, 2);
}

// Spawns the bounce-point effect obj_bounce_point_b (1 point, start data gSpawnStartBouncePointB, 6 entries)
// at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6b04(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x97, obj_bounce_point_b, 0x403F, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStartBouncePointB, 6);
}

/* Spawns the fall-floor point effect (obj_fall_floor_point, type 0x22, 1 point, start data
 * gSpawnStartFallFloorPoint) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6afc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x22, obj_fall_floor_point, 0x403F, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStartFallFloorPoint, 2);
}

/* Spawns a point-model effect at (x, y, z) that runs obj_place_point_c; flag
 * goes in both flag words. */
void spawn_cb_ae89(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_place_point_c, 0x417A, 0, 0, 1, flag, flag, NULL, 0);
}

/* Spawns the point effect (attr 0x4179) at x, y, z with callback obj_place_point_b; flag is passed as both
 * of the spawn's flag arguments. */
void spawn_cb_ad95(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_place_point_b, 0x4179, 0, 0, 1, flag, flag, NULL, 0);
}

/* Spawns the point effect (attr 0x4178) at x, y, z with callback obj_place_point; flag is passed as
 * both of the spawn's flag arguments. */
void spawn_cb_aca1(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_place_point, 0x4178, 0, 0, 1, flag, flag, NULL, 0);
}

/* Spawns a point-model effect at (x, y, z) that runs obj_fixed_point_b; flag
 * goes in both flag words. */
void spawn_cb_ab9d(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_fixed_point_b, 0x4179, 0, 0, 1, flag, flag, NULL, 0);
}

/* Spawns a point-model effect at (x, y, z) that runs obj_fixed_point; flag
 * goes in both flag words. */
void spawn_cb_aa99(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_fixed_point, 0x4178, 0, 0, 1, flag, flag, NULL, 0);
}

/* Spawns a sliding point effect (1 point, delay 9, key 0x416B) at x, y, z with obj_slide_point as its
 * step function. flag sets both of the spawned object's flag bits (bit 7 and bit 6). */
void spawn_tbl_6af8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 9, obj_slide_point, 0x416B, 1, 0, 1, flag, flag, (u32 *)gSpawnStartSlidePoint, 1);
}

/* Spawns a bouncing point effect (1 point, delay 0x65, key 0x4043) at x, y, z with obj_bounce_point as
 * its step function. flag sets both of the spawned object's flag bits (bit 7 mirrors the spin, bit 6
 * is the mirror flag). */
void spawn_tbl_6ae0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x65, obj_bounce_point, 0x4043, 0, 0, 1, flag, flag, (u32 *)gSpawnStartBouncePoint,
                 6);
}

/* Spawns the falling-point effect obj_fall_point_b (start data gStartObjFallPointB) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6ad0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x79, obj_fall_point_b, 0x400B, 1, 0, 1, flag, flag, (u32 *)gStartObjFallPointB, 4);
}

/* Spawns the falling point effect obj_fall_point (1 point, start data gStartObjFallPoint) at x, y, z.
 * flag goes to both flag arguments of fx_obj_spawn. */
void spawn_tbl_6ac0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x79, obj_fall_point, 0x4002, 1, 0, 1, flag, flag, (u32 *)gStartObjFallPoint, 4);
}

// Spawns the spin-model5 effect (obj_spin_model5) at x, y, z. flag goes to both of fx_obj_spawn's flag
// arguments.
void spawn_tbl_6aac(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x21, obj_spin_model5, 0x4177, 0, 0, 5, flag, flag, (u32 *)gStartObjSpinModel5, 5);
}

/* Spawns the grow-spin point effect (obj_grow_spin_point_a1d4, type 0x15, 1 point, start data
 * gSpawnStartGrowSpinPointA1d4) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6aa4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x15, obj_grow_spin_point_a1d4, 0x4040, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStartGrowSpinPointA1d4, 2);
}

/* Spawns the spin-and-zoom effect obj_spin_zoom5_9f20 (5 points, start data gStartObjSpinZoom59f20) at x, y, z.
 * flag goes to both flag arguments of fx_obj_spawn. */
void spawn_tbl_6a90(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x21, obj_spin_zoom5_9f20, 0x4176, 0, 0, 5, flag, flag,
                 (u32 *)gStartObjSpinZoom59f20, 5);
}

// Spawns the zoom-spin effect obj_zoom_spin6_9cc8 (6 points, start data gStartObjZoomSpin69cc8, 4 entries)
// at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6a80(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x22, obj_zoom_spin6_9cc8, 0x4167, 0, 0, 6, flag, flag,
                 (u32 *)gStartObjZoomSpin69cc8, 4);
}

// Spawns the zoom-spin effect obj_zoom_spin6_9a84 (6 points, start data gStartObjZoomSpin69a84, 4 entries)
// at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6a70(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x19, obj_zoom_spin6_9a84, 0x4167, 0, 0, 6, flag, flag,
                 (u32 *)gStartObjZoomSpin69a84, 4);
}

/* Spawns the grow-spin-shrink effect obj_grow_spin_shrink_9924 (start data gStartObjGrowSpinShrink9924) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6a60(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x45, obj_grow_spin_shrink_9924, 0x4168, 0, 0, 1, flag, flag,
                 (u32 *)gStartObjGrowSpinShrink9924, 4);
}

/* Spawns the drift-spin effect with late shrink (obj_drift_spin_late_shrink_97a4, type 0x1A, 1 point,
 * 7 start entries from gStartObjDriftSpinLateShrink97a4) at x, y, z. flag goes to fx_obj_spawn's first
 * flag argument; the second is 0. */
void spawn_tbl_6a44(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_drift_spin_late_shrink_97a4, 0x4165, 0, 0, 1, flag, 0,
                 (u32 *)gStartObjDriftSpinLateShrink97a4, 7);
}

/* Spawns the drift-grow effect (obj_drift_grow_9664, type 0x14, 1 point, 5 start entries from
 * gStartObjDriftGrow9664) at x, y, z. flag goes to fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_6a30(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x14, obj_drift_grow_9664, 0x415F, 1, 0, 1, flag, 0, (u32 *)gStartObjDriftGrow9664,
                 5);
}

// Spawns the zoom-tilt effect obj_zoom_tilt_model2_948c (2 points, start data gStartObjZoomTiltModel2948c)
// at x, y, z. flag goes to fx_obj_spawn's first flag argument; the second flag argument is 0.
void spawn_tbl_6a28(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_tilt_model2_948c, 0x415B, 0, 0, 2, flag, 0,
                 (u32 *)gStartObjZoomTiltModel2948c, 2);
}

/* Spawns the zoom-and-tilt effect obj_zoom_tilt_model2_92b4 (2 points, start data gStartObjZoomTiltModel292b4)
 * at x, y, z. flag goes to fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_6a20(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_tilt_model2_92b4, 0x4159, 0, 0, 2, flag, 0,
                 (u32 *)gStartObjZoomTiltModel292b4, 2);
}

/* Spawns the drifting-point effect obj_drift_point_9190 (start data gStartObjDriftPoint9190) at x, y, z.
 * flag goes to the first flag argument of fx_obj_spawn; the second is 0. */
void spawn_tbl_6a10(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_9190, 0x415A, 0, 0, 1, flag, 0, (u32 *)gStartObjDriftPoint9190,
                 4);
}

/* Spawns the drift-shrink effect (obj_drift_shrink_9050, type 0x11, 1 point, 5 start entries from
 * gStartObjDriftShrink9050) at x, y, z. flag goes to fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_69fc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x11, obj_drift_shrink_9050, 0x415F, 1, 0, 1, flag, 0,
                 (u32 *)gStartObjDriftShrink9050, 5);
}

// Spawns the fall-spin effect obj_fall_x_spin_point_8ef8 (1 point, start data gStartObjFallXSpinPoint8ef8,
// 5 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_69e8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x29, obj_fall_x_spin_point_8ef8, 0x40B0, 1, 0, 1, flag, flag,
                 (u32 *)gStartObjFallXSpinPoint8ef8, 5);
}

/* Spawns the bounce effect obj_bounce_x_point_8da4 (6 points, start data gStartObjBounceXPoint8da4) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_69d0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x3D, obj_bounce_x_point_8da4, 0x40C8, 8, 0, 1, flag, flag,
                 (u32 *)gStartObjBounceXPoint8da4, 6);
}

/* Spawns a bounce-x point effect at (x, y, z) with callback obj_bounce_x_point_8c50, type 0x3D, attribute
 * 0x40C6 and mode 8, using `flag` for both flags and gStartObjBounceXPoint8c50 as the start table. */
void spawn_tbl_69b8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x3D, obj_bounce_x_point_8c50, 0x40C6, 8, 0, 1, flag, flag,
                 (u32 *)gStartObjBounceXPoint8c50, 6);
}

/* Spawns the shrink-in-y point effect with a 5-point offset (obj_shrink_y_offset5_8b30, start table
 * gStartObjShrinkYOffset58b30) at (x, y, z). flag is used for both flags. */
void spawn_tbl_69b0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 9, obj_shrink_y_offset5_8b30, 0x40E1, 1, 0, 5, flag, flag,
                 (u32 *)gStartObjShrinkYOffset58b30, 2);
}

/* Spawns the shrinking-Y effect object at (x, y, z) with the given flag, using its callback
 * (obj_shrink_y_offset5_8a10) and the start-offset table gStartObjShrinkYOffset58a10. */
void spawn_tbl_69a8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 9, obj_shrink_y_offset5_8a10, 0x40E0, 1, 0, 5, flag, flag,
                 (u32 *)gStartObjShrinkYOffset58a10, 2);
}

// Spawns the shrink-y point effect at (x, y, z), with 5 points that start from the
// gStartObjShrinkYOffset588f0 table; flag is passed as both flag arguments.
void spawn_tbl_69a0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 9, obj_shrink_y_offset5_88f0, 0x40E6, 1, 0, 5, flag, flag,
                 (u32 *)gStartObjShrinkYOffset588f0, 2);
}

/* Spawns the spin-and-zoom effect obj_spin_zoom5_863c (type 0x15, 5 points, start data
 * gStartObjSpinZoom5863c) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_698c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x15, obj_spin_zoom5_863c, 0x4175, 0, 0, 5, flag, flag,
                 (u32 *)gStartObjSpinZoom5863c, 5);
}

/* Spawns a drift-spin-shrink point effect at (x, y, z) with callback obj_drift_spin_shrink_84d0, type 0x15,
 * attribute 0x40AA and mode 0x2E, using `flag` for both flags and gStartObjDriftSpinShrink84d0 as the start table. */
void spawn_tbl_6974(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x15, obj_drift_spin_shrink_84d0, 0x40AA, 0x2E, 0, 1, flag, flag,
                 (u32 *)gStartObjDriftSpinShrink84d0, 6);
}

/* Spawns the bouncing spin-point effect obj_bounce_spin16_point_8350 (start data gStartObjBounceSpin16Point8350)
 * at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_695c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x65, obj_bounce_spin16_point_8350, 0x40AD, 0, 0, 1, flag, flag,
                 (u32 *)gStartObjBounceSpin16Point8350, 6);
}

/* Spawns the bouncing spin-point effect obj_bounce_spin16_point_81d0 (start data gStartObjBounceSpin16Point81d0)
 * at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6944(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x65, obj_bounce_spin16_point_81d0, 0x40AC, 0, 0, 1, flag, flag,
                 (u32 *)gStartObjBounceSpin16Point81d0, 6);
}

/* Spawns the bounce-spin point effect (obj_bounce_spin_point_8050, type 0x65, 1 point, 6 start entries
 * from gStartObjBounceSpinPoint8050) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_692c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x65, obj_bounce_spin_point_8050, 0x40AF, 0, 0, 1, flag, flag,
                 (u32 *)gStartObjBounceSpinPoint8050, 6);
}

/* Spawns the drifting effect obj_drift_y_keep_7f40 (start data gStartObjDriftYKeep7f40) at x, y, z.
 * flag goes to the first flag argument of fx_obj_spawn; the second is 0. */
void spawn_tbl_6924(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1F, obj_drift_y_keep_7f40, 0x40F4, 0, 0, 1, flag, 0,
                 (u32 *)gStartObjDriftYKeep7f40, 2);
}

// Spawns the vertical-drift effect obj_drift_y_3060_7e24 (1 point, start state gSpawnStateDriftY691c,
// 2 entries) at x, y, z. flag goes to fx_obj_spawn's first flag argument; the second flag argument is 0.
void spawn_tbl_691c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_drift_y_3060_7e24, 0x4183, 0, 0, 1, flag, 0, (u32 *)gSpawnStateDriftY691c,
                 2);
}

/* Spawns the drifting point effect obj_drift_y_60c0_7d08 (1 point, start state gSpawnStateDriftY6914) at
 * x, y, z. flag goes to fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_6914(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_drift_y_60c0_7d08, 0x4183, 0, 0, 1, flag, 0, (u32 *)gSpawnStateDriftY6914,
                 2);
}

// Spawns the slide-speed point effect (obj_slide_speed_point) at x, y, z. flag goes to fx_obj_spawn's first
// flag argument; the second is 0.
void spawn_tbl_690c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_slide_speed_point, 0x4183, 0, 0, 1, flag, 0,
                 (u32 *)gSpawnStateSlideSpeed690c, 2);
}

/* Spawns the falling spin-point effect obj_fall_spin_point_b (start data gSpawnStateFallSpinB68f8) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_68f8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x33, obj_fall_spin_point_b, 0x4079, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStateFallSpinB68f8, 5);
}

/* Spawns the falling spin-point effect obj_fall_spin_point_a (start data gSpawnStateFallSpinA68e4) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_68e4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x33, obj_fall_spin_point_a, 0x4079, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStateFallSpinA68e4, 5);
}

/* Spawns the bouncing turn-point effect obj_bounce_turn_point (start data gSpawnStateBounceTurn68cc) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_68cc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x65, obj_bounce_turn_point, 0x4110, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStateBounceTurn68cc, 6);
}

// Spawns the spin-tilt model5 effect (obj_spin_tilt67_model5) at x, y, z. flag goes to both of fx_obj_spawn's
// flag arguments.
void spawn_tbl_68b8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x22, obj_spin_tilt67_model5, 0x4165, 0, 0, 5, flag, flag,
                 (u32 *)gSpawnStateSpinTilt6768b8, 5);
}

/* Spawns the spin effect obj_spin_swap_model5 (5 points, start state gSpawnStateSpinSwap68a4) at x, y, z.
 * flag goes to both flag arguments of fx_obj_spawn. */
void spawn_tbl_68a4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x22, obj_spin_swap_model5, 0x4165, 0, 0, 5, flag, flag,
                 (u32 *)gSpawnStateSpinSwap68a4, 5);
}

// Spawns the spin-hop effect obj_spin_hop_rot45_model5 at x, y, z, using the start state in
// gSpawnStateSpinHop456890 (5 words). flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6890(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x22, obj_spin_hop_rot45_model5, 0x4165, 0, 0, 5, flag, flag,
                 (u32 *)gSpawnStateSpinHop456890, 5);
}

/* Spawns the spin-hop model effect obj_spin_hop_rot90_model5 (start data gSpawnStateSpinHop90687c) at x, y, z.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_687c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x22, obj_spin_hop_rot90_model5, 0x4165, 0, 0, 5, flag, flag,
                 (u32 *)gSpawnStateSpinHop90687c, 5);
}

// Spawns the swinging point effect (obj_swing_point) at x, y, z. flag goes to both of fx_obj_spawn's flag
// arguments.
void spawn_tbl_686c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x51, obj_swing_point, 0x416C, 0, 0, 1, flag, flag, (u32 *)gSpawnStateSwing686c, 4);
}

/* Spawns the hopping point effect (obj_bounce_reverse_point, 4 start entries from gSpawnStateBounceReverse685c)
 * at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_685c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x51, obj_bounce_reverse_point, 0x416C, 1, 0, 1, flag, flag,
                 (u32 *)gSpawnStateBounceReverse685c, 4);
}

/* Spawns the turn-zoom-4 point effect at (x, y, z), with four points that start from the
 * gSpawnStateTurnZoom46854 data. */
void spawn_tbl_6854(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_turn_zoom4_6748, 0x415B, 1, 0, 4, flag, 0, (u32 *)gSpawnStateTurnZoom46854,
                 2);
}

// Spawns the tilt-zoom-8 point effect at (x, y, z), with 8 points that start from the
// gSpawnStateTiltZoom8684c table; flag is the first of the two flag arguments.
void spawn_tbl_684c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom8_6560, 0x415B, 1, 0, 8, flag, 0, (u32 *)gSpawnStateTiltZoom8684c,
                 2);
}

/* Spawns the turning, zooming 4-point effect (obj_turn_zoom4_6310, start table
 * gSpawnStateTurnZoom46844) at (x, y, z). flag is passed as the first flag only. */
void spawn_tbl_6844(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_turn_zoom4_6310, 0x4159, 1, 0, 4, flag, 0, (u32 *)gSpawnStateTurnZoom46844,
                 2);
}

/* Spawns a tilt-zoom point effect at (x, y, z) with callback obj_tilt_zoom8_6128, attribute 0x4159, mode 1
 * and 8 points, using `flag` for the first flag and 0 for the second, and gSpawnStateTiltZoom8683c as the start table. */
void spawn_tbl_683c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom8_6128, 0x4159, 1, 0, 8, flag, 0, (u32 *)gSpawnStateTiltZoom8683c,
                 2);
}

// Spawns the falling point effect (obj_fall_y_1830) at x, y, z. flag goes to both of fx_obj_spawn's flag
// arguments.
void spawn_tbl_6834(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x29, obj_fall_y_1830, 0x4183, 0, 0, 1, flag, flag, (u32 *)gSpawnStateFallY6834, 2);
}

// Spawns the falling point effect (obj_fall_y_3060, start data gSpawnStateFallY682c) at x, y, z. flag goes to
// both of fx_obj_spawn's flag arguments.
void spawn_tbl_682c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x24, obj_fall_y_3060, 0x4183, 0, 0, 1, flag, flag, (u32 *)gSpawnStateFallY682c, 2);
}

// Spawns the fall point effect obj_fall_y_60c0 (1 point, start data gSpawnStateFallY6824, 2 entries)
// at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6824(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x20, obj_fall_y_60c0, 0x4183, 0, 0, 1, flag, flag, (u32 *)gSpawnStateFallY6824, 2);
}

/* Spawns the drifting point effect obj_drift_y_1830 (1 point, start state gSpawnStateDriftY681c) at x, y, z.
 * flag goes to fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_681c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_drift_y_1830, 0x4183, 0, 0, 1, flag, 0, (u32 *)gSpawnStateDriftY681c, 2);
}

// Spawns the drifting point effect (obj_drift_y_3060) at x, y, z. flag goes to fx_obj_spawn's first flag
// argument; the second is 0.
void spawn_tbl_6814(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_drift_y_3060, 0x4183, 0, 0, 1, flag, 0, (u32 *)gSpawnStateDriftY6814, 2);
}

/* Spawns the drifting point effect (obj_drift_y_60c0, 2 start entries from gSpawnStateDriftY680c) at x, y, z.
 * flag goes to fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_680c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_drift_y_60c0, 0x4183, 0, 0, 1, flag, 0, (u32 *)gSpawnStateDriftY680c, 2);
}

/* Spawns the turn-and-zoom effect obj_turn_zoom4_5830 (type 0x15, 4 points, 2 start entries from
 * gSpawnStateTurnZoom46804) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6804(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x15, obj_turn_zoom4_5830, 0x4165, 0, 0, 4, flag, flag,
                 (u32 *)gSpawnStateTurnZoom46804, 2);
}

// Spawns the growing, zooming point effect (obj_grow_zoom_point) at x, y, z. flag goes to both of
// fx_obj_spawn's flag arguments.
void spawn_tbl_6800(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 5, obj_grow_zoom_point, 0x40D3, 0, 0, 1, flag, flag, (u32 *)gSpawnStateGrowZoom6800,
                 1);
}

/* Spawns the pulsing-zoom point effect obj_pulse_zoom_point (1 point, start state gSpawnStatePulseZoom67f8)
 * at x, y, z. flag goes to both flag arguments of fx_obj_spawn. */
void spawn_tbl_67f8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x8D, obj_pulse_zoom_point, 0x40D3, 1, 0, 1, flag, flag,
                 (u32 *)gSpawnStatePulseZoom67f8, 2);
}

// Spawns the spin-rise model12 effect (obj_spin_rise_model12) at x, y, z. flag goes to both of fx_obj_spawn's
// flag arguments.
void spawn_tbl_67e8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x47, obj_spin_rise_model12, 0x40C4, 0, 0, 0xC, flag, flag,
                 (u32 *)gSpawnStartSpinRiseModel12, 4);
}

// Spawns the spin-rise model3 effect obj_spin_rise_model3_c (3 points, type 0x47, start data
// gSpawnStartSpinRiseModel3C, 4 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_67d8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x47, obj_spin_rise_model3_c, 0x40C4, 0, 0, 3, flag, flag,
                 (u32 *)gSpawnStartSpinRiseModel3C, 4);
}

// Spawns the spin-rise model3 effect (obj_spin_rise_model3_b) at x, y, z. flag goes to both of fx_obj_spawn's
// flag arguments.
void spawn_tbl_67c8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x47, obj_spin_rise_model3_b, 0x40C4, 0, 0, 3, flag, flag,
                 (u32 *)gSpawnStartSpinRiseModel3B, 4);
}

/* Spawns the spin-and-rise effect obj_spin_rise_model3_a (type 0x47, 3 points, 4 start entries from
 * gSpawnStartSpinRiseModel3A) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_67b8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x47, obj_spin_rise_model3_a, 0x40C4, 0, 0, 3, flag, flag,
                 (u32 *)gSpawnStartSpinRiseModel3A, 4);
}

/* Spawns the spinning rise effect (obj_spin_rise_model3_fast, 3 pieces, 4 start entries from
 * gSpawnStartSpinRiseModel3Fast) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_67a8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x47, obj_spin_rise_model3_fast, 0x40C4, 0, 0, 3, flag, flag,
                 (u32 *)gSpawnStartSpinRiseModel3Fast, 4);
}

// Spawns the plain bouncing point effect (obj_bounce_point_plain) at x, y, z. flag goes to both of
// fx_obj_spawn's flag arguments.
void spawn_tbl_679c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x29, obj_bounce_point_plain, 0x416D, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStartBouncePointPlain, 3);
}

/* Spawns the bounce-zoom effect obj_bounce_zoom_model10 (type 0x97, 10 points, 5 start entries from
 * gSpawnStartBounceZoomModel10) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6788(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x97, obj_bounce_zoom_model10, 0x416D, 0, 0, 0xA, flag, flag,
                 (u32 *)gSpawnStartBounceZoomModel10, 5);
}

// Spawns the bounce-zoom point effect obj_bounce_zoom_point_b (1 point, type 0x83, start data
// gSpawnStartBounceZoomPointB, 5 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6774(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x83, obj_bounce_zoom_point_b, 0x416D, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStartBounceZoomPointB, 5);
}

/* Spawns the bounce-zoom point effect obj_bounce_zoom_point_a (type 0x83, 1 point, 5 start entries from
 * gSpawnStartBounceZoomPointA) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6760(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x83, obj_bounce_zoom_point_a, 0x416E, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStartBounceZoomPointA, 5);
}

/* Spawns the bounce-point effect obj_bounce_point_40dc (type 0x97, 1 point, 3 start entries from
 * gSpawnStartBouncePoint40dc) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6754(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x97, obj_bounce_point_40dc, 0x416D, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStartBouncePoint40dc, 3);
}

// Spawns the bounce point effect obj_bounce_point_3fb0 (1 point, type 0x97, start data
// gSpawnStartBouncePoint3fb0, 3 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6748(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x97, obj_bounce_point_3fb0, 0x416D, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStartBouncePoint3fb0, 3);
}

// Spawns the damped zoom-turn point effect (obj_damped_zoom_turn_points_3d24) at x, y, z. flag goes to both
// of fx_obj_spawn's flag arguments.
void spawn_tbl_6738(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x47, obj_damped_zoom_turn_points_3d24, 0x416C, 0, 0, 3, flag, flag,
                 (u32 *)gSpawnStartDampedZoomTurnPoints3d24, 4);
}

/* Spawns obj_grow_turn_points_3ac0 at (x, y, z), using the three start entries in gSpawnStartGrowTurnPoints3ac0.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_672c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xB5, obj_grow_turn_points_3ac0, 0x416C, 0, 0, 3, flag, flag,
                 (u32 *)gSpawnStartGrowTurnPoints3ac0, 3);
}

/* Spawns the scroll-bounce point effect obj_scroll_bounce_point_3978 (type 0x43, 1 point, 4 start entries
 * from gSpawnStartScrollBouncePoint3978) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_671c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x43, obj_scroll_bounce_point_3978, 0x415F, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStartScrollBouncePoint3978, 4);
}

/* Spawns the scroll point effect obj_scroll_point_3858 at (x, y, z), using the start table
 * gSpawnStartScrollPoint3858 (2 entries). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6714(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x25, obj_scroll_point_3858, 0x415F, 0, 0, 1, flag, flag,
                 (u32 *)gSpawnStartScrollPoint3858, 2);
}

// Spawns the spring-turn point effect (obj_spring_turn_points_35f0) at x, y, z. flag goes to both of
// fx_obj_spawn's flag arguments.
void spawn_tbl_6708(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xA1, obj_spring_turn_points_35f0, 0x415F, 0, 0, 2, flag, flag,
                 (u32 *)gSpawnStartSpringTurnPoints35f0, 3);
}

// Spawns the spring-turn effect obj_spring_turn_points_3388 at x, y, z for 2 points, using the start data in
// gSpawnStartSpringTurnPoints3388 (3 words). flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_66fc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xA1, obj_spring_turn_points_3388, 0x415F, 0, 0, 2, flag, flag,
                 (u32 *)gSpawnStartSpringTurnPoints3388, 3);
}

// Spawns the spring-turn point effect obj_spring_turn_points_3120 (2 points, type 0xA1, start data
// gSpawnStartSpringTurnPoints3120, 3 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_66f0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xA1, obj_spring_turn_points_3120, 0x415F, 0, 0, 2, flag, flag,
                 (u32 *)gSpawnStartSpringTurnPoints3120, 3);
}

// Spawns the spring-turn points effect obj_spring_turn_points_2eb8 (type 0xA1, 2 points, 3 start entries
// from gSpawnStartSpringTurnPoints2eb8) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_66e4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xA1, obj_spring_turn_points_2eb8, 0x415F, 0, 0, 2, flag, flag,
                 (u32 *)gSpawnStartSpringTurnPoints2eb8, 3);
}

/* Spawns the spring-turn points effect obj_spring_turn_points_2c50 (type 0xA1, 2 points, 3 start entries
 * from gSpawnStartSpringTurnPoints2c50) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_66d8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xA1, obj_spring_turn_points_2c50, 0x415F, 0, 0, 2, flag, flag,
                 (u32 *)gSpawnStartSpringTurnPoints2c50, 3);
}

// Spawns the grow-spin point effect (obj_grow_spin_points_2980) at x, y, z. flag goes to both of
// fx_obj_spawn's flag arguments.
void spawn_tbl_66d4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xF1, obj_grow_spin_points_2980, 0x4165, 0, 0, 8, flag, flag,
                 (u32 *)gSpawnStartGrowSpinPoints2980, 1);
}

// Spawns the grow-spin effect obj_grow_spin_points_26d0 at x, y, z for 8 points, using the start data in
// gSpawnStartGrowSpinPoints26d0 (1 word). flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_66d0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xF1, obj_grow_spin_points_26d0, 0x415F, 0, 0, 8, flag, flag,
                 (u32 *)gSpawnStartGrowSpinPoints26d0, 1);
}

// Spawns the grow-spin point effect (obj_grow_spin_points_2428) at x, y, z. flag goes to both of
// fx_obj_spawn's flag arguments.
void spawn_tbl_66cc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xF1, obj_grow_spin_points_2428, 0x415F, 0, 0, 8, flag, flag,
                 (u32 *)gSpawnStartGrowSpinPoints2428, 1);
}

// Spawns the grow-spin points effect obj_grow_spin_points_2180 (10 points, type 0xF1, start data
// gSpawnStartGrowSpinPoints2180, 1 entry) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_66c8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xF1, obj_grow_spin_points_2180, 0x415E, 0, 0, 0xA, flag, flag,
                 (u32 *)gSpawnStartGrowSpinPoints2180, 1);
}

/* Spawns the rise-turn points effect obj_rise_turn_points_1f4c (type 0x3D, 2 points, 2 start entries from
 * gSpawnStartRiseTurnPoints1f4c) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_66c0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x3D, obj_rise_turn_points_1f4c, 0x4165, 0, 0, 2, flag, flag,
                 (u32 *)gSpawnStartRiseTurnPoints1f4c, 2);
}

// Spawns the jump-zoom-turn effect (obj_jump_zoom_turn_points_1cb8, 8 points, start data
// gSpawnStartJumpZoomTurnPoints1cb8,
// 5 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_66ac(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x29, obj_jump_zoom_turn_points_1cb8, 0x4165, 0, 0, 8, flag, flag,
                 (u32 *)gSpawnStartJumpZoomTurnPoints1cb8, 5);
}

// Spawns the zoom-tilt-rise effect obj_zoom_tilt_rise8_1a5c at x, y, z for 8 points, using the start data in
// gSpawnStartZoomTiltRise81a5c (3 words). flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_66a0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x79, obj_zoom_tilt_rise8_1a5c, 0x4165, 0, 0, 8, flag, flag,
                 (u32 *)gSpawnStartZoomTiltRise81a5c, 3);
}

// Spawns the zoom-quarter-spin point effect (obj_zoom_quarter_spin8_1804) at x, y, z. flag goes to both of
// fx_obj_spawn's flag arguments.
void spawn_tbl_6694(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x79, obj_zoom_quarter_spin8_1804, 0x4165, 0, 0, 8, flag, flag,
                 (u32 *)gSpawnStartZoomQuarterSpin81804, 3);
}

// Spawns the zoom-tilt effect obj_zoom_tilt10_1620 at x, y, z for 10 points, using the start data in
// gSpawnStartZoomTilt101620 (2 words). flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_668c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1F, obj_zoom_tilt10_1620, 0x4165, 0, 0, 0xA, flag, flag,
                 (u32 *)gSpawnStartZoomTilt101620, 2);
}

// Spawns the quarter-zoom, 10-point effect (obj_zoom_quarter10_1440, start data gSpawnStartZoomQuarter101440,
// 2 entries)
// at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6684(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1F, obj_zoom_quarter10_1440, 0x4165, 0, 0, 0xA, flag, flag,
                 (u32 *)gSpawnStartZoomQuarter101440, 2);
}

// Spawns the zoom-tilt-rise effect obj_zoom_tilt_rise8_11dc (8 points, type 0x47, start data
// gSpawnStartZoomTiltRise811dc, 3 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6678(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x47, obj_zoom_tilt_rise8_11dc, 0x4165, 0, 0, 8, flag, flag,
                 (u32 *)gSpawnStartZoomTiltRise811dc, 3);
}

// Spawns the zoom-quarter-spin point effect (obj_zoom_quarter_spin8_0f78) at x, y, z. flag goes to both of
// fx_obj_spawn's flag arguments.
void spawn_tbl_666c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x47, obj_zoom_quarter_spin8_0f78, 0x4165, 0, 0, 8, flag, flag,
                 (u32 *)gPointModelStartZoomQuarterSpin80f78, 3);
}

// Spawns the zoom-quarter-spin effect obj_zoom_quarter_spin8_0d14 at x, y, z for 8 points, using the point-
// model start data in gPointModelStartZoomQuarterSpin80d14 (3 words). flag goes to both of fx_obj_spawn's
// flag arguments.
void spawn_tbl_6660(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1F, obj_zoom_quarter_spin8_0d14, 0x4165, 0, 0, 8, flag, flag,
                 (u32 *)gPointModelStartZoomQuarterSpin80d14, 3);
}

// Spawns the zoom-fall effect (obj_zoom_fall6_0a80, 6 points, start data gPointModelStartZoomFall60a80, 5
// entries)
// at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_664c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x15, obj_zoom_fall6_0a80, 0x4165, 0, 0, 6, flag, flag,
                 (u32 *)gPointModelStartZoomFall60a80, 5);
}

// Spawns the zoom-spin point effect (obj_zoom_spin8_07fc) at x, y, z. flag goes to both of fx_obj_spawn's
// flag arguments.
void spawn_tbl_6640(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin8_07fc, 0x4159, 0, 0, 8, flag, flag,
                 (u32 *)gPointModelStartZoomSpin807fc, 3);
}

// Spawns the zoom-spin effect obj_zoom_spin8_0578 at x, y, z for 8 points, using the point-model start data
// in gPointModelStartZoomSpin80578 (3 words). flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6634(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin8_0578, 0x4159, 0, 0, 8, flag, flag,
                 (u32 *)gPointModelStartZoomSpin80578, 3);
}

// Spawns the zoom-spin point effect obj_zoom_spin8_0308 (8 points, attr 0x4159, start data
// gPointModelStartZoomSpin80308, 3 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6628(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_spin8_0308, 0x4159, 0, 0, 8, flag, flag,
                 (u32 *)gPointModelStartZoomSpin80308, 3);
}

// Spawns the record X-drift point effect obj_rec_x_drift_01d8 (1 point, type 0x11, start data
// gPointModelStartRecXDrift01d8, 2 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6620(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x11, obj_rec_x_drift_01d8, 0x4184, 1, 0, 1, flag, flag,
                 (u32 *)gPointModelStartRecXDrift01d8, 2);
}

// Spawns the falling-acceleration point effect (obj_fall_accel_00cc, start data
// gPointModelStartFallAccel00cc, 2 entries)
// at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6618(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xC, obj_fall_accel_00cc, 0x4184, 0, 0, 1, flag, flag,
                 (u32 *)gPointModelStartFallAccel00cc, 2);
}

/* Spawns the falling-acceleration point effect obj_fall_accel_ffc0 (type 0xC, 1 point, start data
 * gPointModelStartFallAccelFfc0, 2 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6610(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xC, obj_fall_accel_ffc0, 0x4184, 1, 0, 1, flag, flag,
                 (u32 *)gPointModelStartFallAccelFfc0, 2);
}

/* Spawns the sideways-drifting point effect obj_rec_x_drift_fe90 at x, y, z (type 0x11, 1 point, start data
 * gPointModelStartRecXDriftFe90, 2 entries). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6608(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x11, obj_rec_x_drift_fe90, 0x4184, 0, 0, 1, flag, flag,
                 (u32 *)gPointModelStartRecXDriftFe90, 2);
}

// Spawns the falling-accelerating effect obj_fall_accel_fd84 at x, y, z for 1 point, using the point-model
// start data in gPointModelStartFallAccelFd84 (2 words). flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6600(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xC, obj_fall_accel_fd84, 0x4184, 1, 0, 1, flag, flag,
                 (u32 *)gPointModelStartFallAccelFd84, 2);
}

// Spawns a point-model object. Parameters 5 to 13 are passed on the stack as one block:
// callback, attribute, mode, a zero word, point count, two flag words, start data, count.

extern const u8 gDriftPointDataCeac[];
extern const u8 gDriftPointDataCfe0[];
extern const u8 gDriftPointDataD114[];
extern const u8 gDriftPointDataD248[];
extern const u8 gDriftXPointDataD37c[];
extern const u8 gPermSpin8DataE08c[];
extern const u8 gPointModelStartAccelTilt5F4e4[];
extern const u8 gPointModelStartAccelTilt9E2c4[];
extern const u8 gPointModelStartAccelTilt9E4f0[];
extern const u8 gPointModelStartAngleZoom4E71c[];
extern const u8 gPointModelStartAngleZoom4E998[];
extern const u8 gPointModelStartAngleZoom8Ec14[];
extern const u8 gPointModelStartDriftPointF2a4[];
extern const u8 gPointModelStartDriftPointF3c4[];
extern const u8 gPointModelStartFallAccelFc78[];
extern const u8 gPointModelStartGlideXF958[];
extern const u8 gPointModelStartRotxZoom12F0c0[];
extern const u8 gPointModelStartSinkOamFa68[];
extern const u8 gPointModelStartTurnZoom12Ee84[];
extern const u8 gPointModelStartZoomTilt4F6dc[];
extern const u8 gPointShrinkDataCb70[];
extern const u8 gSizedPointDataD494[];
extern const u8 gSpinModel4DataD990[];
extern const u8 gStartDataObjModel5ZoomDropAf10[];
extern const u8 gStartDataObjModel8ZoomVel7Oam130Aaa0[];
extern const u8 gStartDataObjModel8ZoomVel7Oam130Acd8[];
extern const u8 gStartDataObjModel8ZoomXslideA770[];
extern const u8 gStartDataObjZoomFixed10Accel9304[];
extern const u8 gStartDataObjZoomFixed5Size1008254[];
extern const u8 gStartDataObjZoomFixed6Accel910c[];
extern const u8 gStartDataObjZoomSpin5Size20084cc[];
extern const u8 gStartDataObjZoomSpin6Shrink8754[];
extern const u8 gStartDataObjZoomSpin6Shrink89c0[];
extern const u8 gStartDataObjZoomSpin6Shrink8c30[];
extern const u8 gStartDataObjZoomSpin6Shrink8ea0[];
extern const u8 gStartDataSpinOffset9ea4[];
extern const u8 gStartDataSpinOffsetA0cc[];
extern const u8 gStartDataSpinScroll9a7c[];
extern const u8 gStartDataSpinScroll9c94[];
extern const u8 gStartDataZoomBounce94fc[];
extern const u8 gStartDataZoomBounce97bc[];
extern const u8 gStartDataZoomTurnA2f8[];
extern const u8 gStartDataZoomTurnA534[];
extern const u8 gTiltModel5DataD5a0[];
extern const u8 gTiltModel5DataD798[];
extern const u8 gPointGrowStartEntry[];
extern const u8 gPointSlideXStartEntryA[];
extern const u8 gPointSlideXStartEntryB[];
extern const u8 gRisingOamStartEntry[];
extern const u8 gZoomFallModel5DataB0e0[];
extern const u8 gZoomModel8DataC07c[];
extern const u8 gZoomModel8DataC274[];
extern const u8 gZoomModel8DataC46c[];
extern const u8 gZoomModel8DataDbf0[];
extern const u8 gZoomModel8Oam180DataC85c[];
extern const u8 gZoomModel8Oam190DataC664[];
extern const u8 gZoomModel8Vel9DataB2d8[];
extern const u8 gZoomModel8Vel9DataB4f0[];
extern const u8 gZoomModel8Vel9DataB708[];
extern const u8 gZoomTilt2DataB920[];
extern const u8 gZoomTilt2DataBcd4[];
extern const u8 gZoomTilt2DataBea8[];
extern const u8 gZoomTilt2OamC0DataBaf4[];

// Spawns the fall-accel point effect obj_fall_accel_fc78 (1 point, attr 0x4184, start data
// gPointModelStartFallAccelFc78, 2 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_65f8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xC, obj_fall_accel_fc78, 0x4184, 0, 0, 1, flag, flag,
                 (u32 *)gPointModelStartFallAccelFc78, 2);
}

// Spawns the rising OAM effect (obj_rise_oam_fb70, 1 point, start data gRisingOamStartEntry, 1 entry) at x,
// y, z.
// flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_65f4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x41, obj_rise_oam_fb70, 0x40DC, 0, 0, 1, flag, flag, (u32 *)gRisingOamStartEntry,
                 1);
}

/* Spawns obj_sink_oam_fa68 at (x, y, z) with one start entry from gPointModelStartSinkOamFa68.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_65f0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 9, obj_sink_oam_fa68, 0x4182, 0, 0, 1, flag, flag,
                 (u32 *)gPointModelStartSinkOamFa68, 1);
}

// Spawns the glide-x point effect at (x, y, z), with one point that starts from the
// gPointModelStartGlideXF958 table; flag is passed as both flag arguments.
void spawn_tbl_65e8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x79, obj_glide_x_f958, 0x400C, 5, 0, 1, flag, flag,
                 (u32 *)gPointModelStartGlideXF958, 2);
}

// Spawns the zoom-tilt point model at (x, y, z) with the start data in gPointModelStartZoomTilt4F6dc.
// flags goes to both flag arguments of fx_obj_spawn.
void spawn_tbl_65dc(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_tilt4_f6dc, 0x415C, 5, 0, 4, flags, 0,
                 (u32 *)gPointModelStartZoomTilt4F6dc, 3);
}

/* Spawns the accelerating tilt effect obj_accel_tilt5_f4e4 (5 points, start table
 * gPointModelStartAccelTilt5F4e4 with 6 entries) at (x, y, z). flag goes to both of fx_obj_spawn's flag
 * arguments. */
void spawn_tbl_65c4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_accel_tilt5_f4e4, 0x4165, 0, 0, 5, flag, flag,
                 (u32 *)gPointModelStartAccelTilt5F4e4, 6);
}

/* Spawns the drifting point effect (obj_drift_point_f3c4, start table gPointModelStartDriftPointF3c4)
 * at (x, y, z). This spawn takes no flags, so flag is unused. */
void spawn_tbl_65b4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_f3c4, 0x4159, 5, 0, 1, 0, 0,
                 (u32 *)gPointModelStartDriftPointF3c4, 4);
}

// Spawns the drift-point effect at (x, y, z): one point, with the gPointModelStartDriftPointF2a4
// table (4 entries). The flag argument is unused.
void spawn_tbl_65a4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_f2a4, 0x4159, 5, 0, 1, 0, 0,
                 (u32 *)gPointModelStartDriftPointF2a4, 4);
}

// Spawns the rotate-x zoom effect obj_rotx_zoom12_f0c0 at x, y, z for 12 points, using the point-model start
// data in gPointModelStartRotxZoom12F0c0 (2 words). flag goes to the first flag argument of fx_obj_spawn; the
// second is 0.
void spawn_tbl_659c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_rotx_zoom12_f0c0, 0x415B, 0, 0, 0xC, flag, 0,
                 (u32 *)gPointModelStartRotxZoom12F0c0, 2);
}

// Spawns the turn-and-zoom point model (obj_turn_zoom12_ee84) at (x, y, z).
// flag sets the object's bit 7; its bit 6 is cleared.
void spawn_tbl_6594(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_turn_zoom12_ee84, 0x415B, 1, 0, 0xC, flag, 0,
                 (u32 *)gPointModelStartTurnZoom12Ee84, 2);
}

// Spawns the angle-zoom point effect obj_angle_zoom8_ec14 (8 points, attr 0x415B, start data
// gPointModelStartAngleZoom8Ec14, 3 entries) at x, y, z. flag goes to the first of fx_obj_spawn's flag
// arguments; the second is always 0.
void spawn_tbl_6588(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_angle_zoom8_ec14, 0x415B, 0, 0, 8, flag, 0,
                 (u32 *)gPointModelStartAngleZoom8Ec14, 3);
}

// Spawns the angle-zoom effect (obj_angle_zoom4_e998, 4 points, start data gPointModelStartAngleZoom4E998, 3
// entries)
// at x, y, z. flag is passed as the first flag argument only.
void spawn_tbl_657c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_angle_zoom4_e998, 0x4159, 0, 0, 4, flag, 0,
                 (u32 *)gPointModelStartAngleZoom4E998, 3);
}

/* Spawns obj_angle_zoom4_e71c at (x, y, z) with three start entries from gPointModelStartAngleZoom4E71c.
 * flag goes to the first flag argument of fx_obj_spawn; the second is 0. */
void spawn_tbl_6570(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_angle_zoom4_e71c, 0x415B, 0, 0, 4, flag, 0,
                 (u32 *)gPointModelStartAngleZoom4E71c, 3);
}

/* Spawns the accelerating tilt effect obj_accel_tilt9_e4f0 (9 points, start table
 * gPointModelStartAccelTilt9E4f0 with 6 entries) at (x, y, z). flag goes to both of fx_obj_spawn's flag
 * arguments. */
void spawn_tbl_6558(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_accel_tilt9_e4f0, 0x417D, 0, 0, 9, flag, flag,
                 (u32 *)gPointModelStartAccelTilt9E4f0, 6);
}

// Spawns the accelerating tilt effect (obj_accel_tilt9_e2c4, 9 points, start data
// gPointModelStartAccelTilt9E2c4,
// 6 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6540(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_accel_tilt9_e2c4, 0x417C, 0, 0, 9, flag, flag,
                 (u32 *)gPointModelStartAccelTilt9E2c4, 6);
}

// Spawns the permanent spin point effect obj_perm_spin8_e08c (8 points, attr 0x4175, start data
// gPermSpin8DataE08c, 3 entries) at x, y, z. flag goes to the second of fx_obj_spawn's flag arguments;
// the first is always 0.
void spawn_tbl_6534(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x15, obj_perm_spin8_e08c, 0x4175, 0, 0, 8, 0, flag, (u32 *)gPermSpin8DataE08c, 3);
}

/* Spawns a fixed point effect (obj_fixed_point_df7c) at the given position. */
void spawn_cb_df7d(u32 posX, u32 posY, u32 posZ, u32 flag)
{
    fx_obj_spawn(posX, posY, posZ, 0, obj_fixed_point_df7c, 0x415B, 5, 0, 1, flag, 0, NULL, 0);
}

// Spawns the fixed point effect obj_fixed_point_de6c (1 point, attr 0x4159, mode 5, no start data) at x, y,
// z.
// flag goes to the first flag argument of fx_obj_spawn; the second is 0.
void spawn_cb_de6d(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_fixed_point_de6c, 0x4159, 5, 0, 1, flag, 0, NULL, 0);
}

/* Spawns a zoom-model8 point object at (x, y, z) that runs obj_zoom_model8_dbf0. The angle
   table is filled only when flag is 0. */
void spawn_tbl_6528(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_model8_dbf0, 0x415B, 1, 0, 8, flag, 0, (u32 *)gZoomModel8DataDbf0, 3);
}

/* Spawns the spinning model effect obj_spin_model4_d990 (4 points, start table gSpinModel4DataD990 with 4
 * entries) at (x, y, z). flag is passed as fx_obj_spawn's second flag argument; the first is 0. */
void spawn_tbl_6518(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x17, obj_spin_model4_d990, 0x4175, 0, 0, 4, 0, flag, (u32 *)gSpinModel4DataD990,
                 4);
}

// Spawns the five-point grow-and-fall effect (obj_tilt_model5_d798, start table
// gTiltModel5DataD798) at (x, y, z); flag is passed as both flag arguments.
void spawn_tbl_6500(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_tilt_model5_d798, 0x4172, 3, 0, 5, flag, flag, (u32 *)gTiltModel5DataD798,
                 6);
}

// Spawns a tilt-model-5 point object at (x, y, z). The start data gTiltModel5DataD5a0
// (6 words) seeds the per-object state, and flag goes to both flag arguments of fx_obj_spawn.
void spawn_tbl_64e8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_tilt_model5_d5a0, 0x4172, 3, 0, 5, flag, flag, (u32 *)gTiltModel5DataD5a0,
                 6);
}

/* Spawns obj_sized_point_d494 at (x, y, z) with the single start entry in gSizedPointDataD494.
 * flag goes to the first flag argument of fx_obj_spawn; the second is 0. */
void spawn_tbl_64e4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_sized_point_d494, 0x4159, 4, 0, 1, flag, 0, (u32 *)gSizedPointDataD494, 1);
}

// Spawns the drifting point effect obj_drift_x_point_d37c (1 point, attr 0x415B, start data
// gDriftXPointDataD37c, 2 entries) at x, y, z. flag goes to the first of fx_obj_spawn's flag arguments;
// the second is always 0.
void spawn_tbl_64dc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_x_point_d37c, 0x415B, 0, 0, 1, flag, 0, (u32 *)gDriftXPointDataD37c,
                 2);
}

// Spawns the drifting point effect (obj_drift_point_d248, 1 point, drift data gDriftPointDataD248, 4 entries)
// at x, y, z. flag is passed as the first flag argument only.
void spawn_tbl_64cc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_d248, 0x4159, 0, 0, 1, flag, 0, (u32 *)gDriftPointDataD248, 4);
}

// Spawns the drifting point effect obj_drift_point_d114 (1 point, attr 0x4159, drift data
// gDriftPointDataD114,
// 4 words: offset and velocity for X and Y) at x, y, z. flag goes to the first of fx_obj_spawn's flag
// arguments;
// the second is always 0.
void spawn_tbl_64bc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_d114, 0x4159, 0, 0, 1, flag, 0, (u32 *)gDriftPointDataD114, 4);
}

/* Spawns the drifting point effect obj_drift_point_cfe0 (1 point, start table gDriftPointDataCfe0 with 4
 * entries) at (x, y, z). flag is passed as fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_64ac(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_cfe0, 0x415B, 0, 0, 1, flag, 0, (u32 *)gDriftPointDataCfe0, 4);
}

// Spawns the drifting point effect obj_drift_point_ceac (1 point, attr 0x415B, start data
// gDriftPointDataCeac, 4 entries) at x, y, z. flag goes to the first of fx_obj_spawn's flag arguments;
// the second is always 0.
void spawn_tbl_649c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_ceac, 0x415B, 0, 0, 1, flag, 0, (u32 *)gDriftPointDataCeac, 4);
}

/* Spawns obj_point_slide_x_oam_160_cd9c at (x, y, z) with the single start entry in gPointSlideXStartEntryB.
 * flag goes to the first flag argument of fx_obj_spawn; the second is 0. */
void spawn_tbl_6498(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_slide_x_oam_160_cd9c, 0x4159, 1, 0, 1, flag, 0,
                 (u32 *)gPointSlideXStartEntryB, 1);
}

/* Spawns the sliding point effect obj_point_slide_x_oam_a0_cc8c (mode 1, 1 point, start table
 * gPointSlideXStartEntryA with 1 entry) at (x, y, z). flag is passed as fx_obj_spawn's first flag
 * argument; the second is 0. */
void spawn_tbl_6494(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_slide_x_oam_a0_cc8c, 0x4159, 1, 0, 1, flag, 0,
                 (u32 *)gPointSlideXStartEntryA, 1);
}

// Spawns the point-shrink effect obj_point_shrink_cb70 (1 point, attr 0x416B, start data
// gPointShrinkDataCb70, 1 entry) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6490(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xC, obj_point_shrink_cb70, 0x416B, 0, 0, 1, flag, flag,
                 (u32 *)gPointShrinkDataCb70, 1);
}

/* Spawns the fixed point effect (type 3, attr 0x416A) at x, y, z with callback obj_point_fixed_ca54; flag is
 * passed as both of the spawn's flag arguments. */
void spawn_cb_ca55(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 3, obj_point_fixed_ca54, 0x416A, 0, 0, 1, flag, flag, NULL, 0);
}

// Spawns the model-8 zoom effect at (x, y, z), with 8 points that start from the
// gZoomModel8Oam180DataC85c table (2 entries). flag is the first of the two flag arguments.
void spawn_tbl_6488(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_oam_180_c85c, 0x4159, 1, 0, 8, flag, 0,
                 (u32 *)gZoomModel8Oam180DataC85c, 2);
}

// Spawns the 8-model zoom point (obj_model8_zoom_oam_190_c664) at (x, y, z) with the start data in
// gZoomModel8Oam190DataC664. flags goes to both flag arguments of fx_obj_spawn.
void spawn_tbl_6480(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_oam_190_c664, 0x4159, 1, 0, 8, flags, 0,
                 (u32 *)gZoomModel8Oam190DataC664, 2);
}

// Spawns the model-8 zoom effect at (x, y, z), with 8 points that start from the
// gZoomModel8DataC46c table (2 entries). flag is the first of the two flag arguments.
void spawn_tbl_6478(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_c46c, 0x4159, 1, 0, 8, flag, 0, (u32 *)gZoomModel8DataC46c, 2);
}

// Spawns the 8-model zoom point (obj_model8_zoom_c274) at (x, y, z) with the start data in
// gZoomModel8DataC274. flags goes to both flag arguments of fx_obj_spawn.
void spawn_tbl_6470(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_c274, 0x415A, 1, 0, 8, flags, 0, (u32 *)gZoomModel8DataC274, 2);
}

// Spawns the 8-model zoom point (obj_model8_zoom_c07c) at (x, y, z) with the start data in
// gZoomModel8DataC07c. flag goes to both flag arguments of fx_obj_spawn.
void spawn_tbl_6468(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_c07c, 0x4159, 1, 0, 8, flag, 0, (u32 *)gZoomModel8DataC07c, 2);
}

// Spawns the tilt-zoom point effect obj_tilt_zoom2_bea8 (2 points, attr 0x4159, start data
// gZoomTilt2DataBea8, 2 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6460(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom2_bea8, 0x4159, 0, 0, 2, flag, flag, (u32 *)gZoomTilt2DataBea8, 2);
}

/* Spawns obj_tilt_zoom2_bcd4 at (x, y, z) with the two start entries in gZoomTilt2DataBcd4.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6458(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom2_bcd4, 0x4159, 0, 0, 2, flag, flag, (u32 *)gZoomTilt2DataBcd4, 2);
}

/* Spawns the tilting zoom effect obj_tilt_zoom2_oam_c0_baf4 (2 points, start table gZoomTilt2OamC0DataBaf4
 * with 2 entries) at (x, y, z). flag is passed as fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_6450(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom2_oam_c0_baf4, 0x4159, 0, 0, 2, flag, 0,
                 (u32 *)gZoomTilt2OamC0DataBaf4, 2);
}

// Spawns the tilt-zoom point effect obj_tilt_zoom2_b920 (2 points, attr 0x4159, start data
// gZoomTilt2DataB920, 2 entries) at x, y, z. flag goes to the first of fx_obj_spawn's flag arguments;
// the second is always 0.
void spawn_tbl_6448(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom2_b920, 0x4159, 0, 0, 2, flag, 0, (u32 *)gZoomTilt2DataB920, 2);
}

/* Spawns obj_model8_zoom_vel9_b708 at (x, y, z) with the two start entries in gZoomModel8Vel9DataB708.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6440(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x15, obj_model8_zoom_vel9_b708, 0x4175, 0, 0, 8, flag, flag,
                 (u32 *)gZoomModel8Vel9DataB708, 2);
}

/* Spawns the zoom-velocity model effect obj_model8_zoom_vel9_b4f0 (type 0x13, 8 points, start data
 * gZoomModel8Vel9DataB4f0, 2 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6438(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_model8_zoom_vel9_b4f0, 0x4175, 0, 0, 8, flag, flag,
                 (u32 *)gZoomModel8Vel9DataB4f0, 2);
}

/* Spawns the zoom effect obj_model8_zoom_vel9_b2d8 (8 points, start table gZoomModel8Vel9DataB2d8 with 2
 * entries) at (x, y, z). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6430(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x11, obj_model8_zoom_vel9_b2d8, 0x4175, 0, 0, 8, flag, flag,
                 (u32 *)gZoomModel8Vel9DataB2d8, 2);
}

/* Spawns the model-5 zoom-fall effect at (x, y, z): five points that start from gZoomFallModel5DataB0e0. */
void spawn_tbl_6418(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_model5_zoom_fall_oam_b0e0, 0x4172, 3, 0, 5, flag, flag,
                 (u32 *)gZoomFallModel5DataB0e0, 6);
}

/* Spawns the model-5 zoom-drop effect obj_model5_zoom_drop_af10 at (x, y, z): five points that start from
 * gStartDataObjModel5ZoomDropAf10 (4 entries). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6408(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_model5_zoom_drop_af10, 0x4175, 0, 0, 5, flag, flag,
                 (u32 *)gStartDataObjModel5ZoomDropAf10, 4);
}

/* Spawns obj_model8_zoom_vel7_oam_130_acd8 at (x, y, z) with the three start entries in
 * gStartDataObjModel8ZoomVel7Oam130Acd8. flag goes to the first flag argument of fx_obj_spawn; the second is 0. */
void spawn_tbl_63fc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_vel7_oam_130_acd8, 0x415B, 0, 0, 8, flag, 0,
                 (u32 *)gStartDataObjModel8ZoomVel7Oam130Acd8, 3);
}

// Spawns the 8-model zoom point (obj_model8_zoom_vel7_oam_130_aaa0) at (x, y, z) with the start data in
// gStartDataObjModel8ZoomVel7Oam130Aaa0. flags goes to both flag arguments of fx_obj_spawn.
void spawn_tbl_63f0(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_vel7_oam_130_aaa0, 0x415B, 4, 0, 8, flags, 0,
                 (u32 *)gStartDataObjModel8ZoomVel7Oam130Aaa0, 3);
}

/* Spawns one static-OAM point object (obj_point_static_oam_160_a99c, one point, no start data) at
 * (x, y, z). flag is passed as fx_obj_spawn's first flag argument; the second is 0. */
void spawn_cb_a99d(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_static_oam_160_a99c, 0x415B, 5, 0, 1, flag, 0, NULL, 0);
}

/* Spawns the zoom-and-slide effect obj_model8_zoom_xslide_a770 (8 points, start table
 * gStartDataObjModel8ZoomXslideA770 with 3 entries) at (x, y, z). flag is passed as fx_obj_spawn's first
 * flag argument; the second is 0. */
void spawn_tbl_63e4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_xslide_a770, 0x4159, 0, 0, 8, flag, 0,
                 (u32 *)gStartDataObjModel8ZoomXslideA770, 3);
}

/* Spawns zoom_turn_a534 at (x, y, z) with the three start entries in gStartDataZoomTurnA534.
 * flag goes to the first flag argument of fx_obj_spawn; the second is 0. */
void spawn_tbl_63d8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, zoom_turn_a534, 0x4159, 0, 0, 8, flag, 0, (u32 *)gStartDataZoomTurnA534, 3);
}

/* Spawns the zoom-turn effect zoom_turn_a2f8 (type 0, 8 points, start data gStartDataZoomTurnA2f8,
 * 3 entries) at x, y, z. flag goes to fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_63cc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, zoom_turn_a2f8, 0x4159, 0, 0, 8, flag, 0, (u32 *)gStartDataZoomTurnA2f8, 3);
}

/* Spawns the spinning offset effect spin_offset_a0cc (4 points, start table gStartDataSpinOffsetA0cc with
 * 3 entries) at (x, y, z). flag is passed as fx_obj_spawn's second flag argument; the first is 0. */
void spawn_tbl_63c0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xF, spin_offset_a0cc, 0x4174, 0, 0, 4, 0, flag, (u32 *)gStartDataSpinOffsetA0cc,
                 3);
}

/* Spawns the spinning-offset point effect spin_offset_9ea4 at x, y, z (type 0xF, 4 points, start data
 * gStartDataSpinOffset9ea4, 3 entries). flag goes to fx_obj_spawn's second flag argument; the first is 0. */
void spawn_tbl_63b4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xF, spin_offset_9ea4, 0x4174, 0, 0, 4, 0, flag, (u32 *)gStartDataSpinOffset9ea4,
                 3);
}

// Spawns the spin-scroll point effect spin_scroll_9c94 (4 points, attr 0x4174, start data
// gStartDataSpinScroll9c94, 2 entries) at x, y, z. flag goes to fx_obj_spawn's second flag argument;
// the first is 0.
void spawn_tbl_63ac(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, spin_scroll_9c94, 0x4174, 0, 0, 4, 0, flag, (u32 *)gStartDataSpinScroll9c94,
                 2);
}

/* Spawns the spin-scroll effect spin_scroll_9a7c (type 0xF, 4 points, start data gStartDataSpinScroll9a7c,
 * 2 entries) at x, y, z. flag goes to fx_obj_spawn's second flag argument; the first is 0. */
void spawn_spin_scroll_9a7c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xF, spin_scroll_9a7c, 0x4174, 0, 0, 4, 0, flag, (u32 *)gStartDataSpinScroll9a7c,
                 2);
}

// Spawns the zoom-bounce effect zoom_bounce_97bc (type 0, mode 4, 4 points, start data
// gStartDataZoomBounce97bc, 7 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_zoom_bounce_97bc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, zoom_bounce_97bc, 0x4173, 4, 0, 4, flag, flag, (u32 *)gStartDataZoomBounce97bc,
                 7);
}

/* Spawns the zoom-bounce effect zoom_bounce_94fc (type 0, mode 4, 4 points, start data
 * gStartDataZoomBounce94fc, 7 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_zoom_bounce_94fc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, zoom_bounce_94fc, 0x4173, 4, 0, 4, flag, flag, (u32 *)gStartDataZoomBounce94fc,
                 7);
}

/* Spawns the zoom effect obj_zoom_fixed10_accel_9304 at x, y, z (type 0x1A, 10 points, start data
 * gStartDataObjZoomFixed10Accel9304, 5 entries). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_fixed10_accel_9304(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_zoom_fixed10_accel_9304, 0x4172, 0, 0, 0xA, flag, flag,
                 (u32 *)gStartDataObjZoomFixed10Accel9304, 5);
}

/* Spawns the fixed-zoom accelerating effect obj_zoom_fixed6_accel_910c (type 0x10, 6 points, start data
 * gStartDataObjZoomFixed6Accel910c, 6 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_fixed6_accel_910c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x10, obj_zoom_fixed6_accel_910c, 0x4172, 0, 0, 6, flag, flag,
                 (u32 *)gStartDataObjZoomFixed6Accel910c, 6);
}

/* Spawns the zoom-spin-shrink effect obj_zoom_spin6_shrink_8ea0 at x, y, z (type 0x25, 6 points, start data
 * gStartDataObjZoomSpin6Shrink8ea0, 5 entries). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_spin6_shrink_8ea0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x25, obj_zoom_spin6_shrink_8ea0, 0x4165, 0, 0, 6, flag, flag,
                 (u32 *)gStartDataObjZoomSpin6Shrink8ea0, 5);
}

// Spawns the zoom-spin-shrink effect obj_zoom_spin6_shrink_8c30 (6 points, start data
// gStartDataObjZoomSpin6Shrink8c30, 5 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag
// arguments.
void spawn_obj_zoom_spin6_shrink_8c30(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1B, obj_zoom_spin6_shrink_8c30, 0x4165, 0, 0, 6, flag, flag,
                 (u32 *)gStartDataObjZoomSpin6Shrink8c30, 5);
}

/* Spawns the zoom-spin-shrink effect obj_zoom_spin6_shrink_89c0 at x, y, z (type 0x1B, 6 points, start data
 * gStartDataObjZoomSpin6Shrink89c0, 5 entries). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_spin6_shrink_89c0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1B, obj_zoom_spin6_shrink_89c0, 0x4165, 0, 0, 6, flag, flag,
                 (u32 *)gStartDataObjZoomSpin6Shrink89c0, 5);
}

// Spawns the zoom-and-spin effect obj_zoom_spin6_shrink_8754 (6 points, attr 0x4165, start data
// gStartDataObjZoomSpin6Shrink8754, 5 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag
// arguments.
void spawn_obj_zoom_spin6_shrink_8754(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1B, obj_zoom_spin6_shrink_8754, 0x4165, 0, 0, 6, flag, flag,
                 (u32 *)gStartDataObjZoomSpin6Shrink8754, 5);
}

/* Spawns the zoom-spin effect obj_zoom_spin5_size200_84cc (type 0x22, 5 points, start data
 * gStartDataObjZoomSpin5Size20084cc, 5 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_spin5_size200_84cc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x22, obj_zoom_spin5_size200_84cc, 0x4165, 0, 0, 5, flag, flag,
                 (u32 *)gStartDataObjZoomSpin5Size20084cc, 5);
}

// Spawns the zoom burst obj_zoom_fixed5_size100_8254 (type 0x1A, 5 points, start data
// gStartDataObjZoomFixed5Size1008254, 4 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag
// arguments.
void spawn_obj_zoom_fixed5_size100_8254(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_zoom_fixed5_size100_8254, 0x4164, 0, 0, 5, flag, flag,
                 (u32 *)gStartDataObjZoomFixed5Size1008254, 4);
}

/* Spawns the point-grow effect obj_point_grow_814c (one point, attr 0x4169, one start entry from
 * gPointGrowStartEntry) at (x, y, z). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_point_grow_814c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 5, obj_point_grow_814c, 0x4169, 0, 0, 1, flag, flag, (u32 *)gPointGrowStartEntry,
                 1);
}
