/* Gliding, sinking and falling-accelerating points, with spinning zoom bursts. */

#include "global.h"
#include "struct/oam_node.h"
#include "struct/obj_list_head.h"
#include "struct/part_obj.h"
#include "struct/model_point.h"
#include "struct/point1_obj.h"
#include "struct/point_obj.h"
#include "point1_obj.h"
#include "system/ram_routines.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"
#include "effect/point_model_glide_sink.h"
#include "globals.h"

// Zoom and tilt: draws the sprite at the 4 model points, turned by the object's yaw and tilted
// back by a fixed angle. The zoom grows each frame while its speed decays.
void obj_zoom_tilt4_f6dc(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    s32 zoom;
    s32 zoomSpeed;
    s32 yaw;
    struct PartObj *sprite;
    u32 *words;
    u32 rowCount;
    u32 cursorTaken;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s16 *cosPtr;
    s16 *sinPtr;
    s32 srcX;
    s32 scaledX;
    s32 scaledY;
    s32 scaledZ;
    s32 rotX;
    s32 rotY;
    s32 rotZ;
    s32 tiltZ;
    s32 t;
    s32 offset;

    words = obj->data;
    zoom = *words++;
    zoomSpeed = *words++;
    yaw = *words++;
    sprite = obj->rec;
    pt.oam = sprite->model;
    rowCount = block_flag_byte(sprite);
    cursorTaken = 0;
    oam_list_rows_b(pt.oam, rowCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 4; i++)
    {
        srcX = *words++;
        pt.x = srcX;
        pt.y = *words++;
        pt.z = *words++;

        // Scale the point by the zoom (8.8 fixed point).
        scaledX = (srcX * zoom) / 0x100;
        pt.x = scaledX;
        scaledY = (pt.y * zoom) / 0x100;
        pt.y = scaledY;
        scaledZ = (pt.z * zoom) / 0x100;
        pt.z = scaledZ;

        // Turn it around the Y axis by the object's yaw.
        rotY = scaledZ;
        rotY = rotY * (*(cosPtr = &gCosineTable[yaw & 0xFF]) / 0x40);
        rotZ = (rotY - (*(sinPtr = &gSineTable[yaw & 0xFF]) / 0x40) * scaledX) / 0x100;
        pt.z = rotZ;
        rotX = (scaledX * (*cosPtr / 0x40) + (*sinPtr / 0x40) * scaledZ) / 0x100;
        pt.x = rotX;

        // Tilt it back around the X axis by angle 12.
        t = scaledY;
        t = t * (gCosineTable[12] / 0x40);
        rotY = (t - (gSineTable[12] / 0x40) * rotZ) / 0x100;
        pt.y = rotY;
        tiltZ = ((rotZ * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * scaledY)) / 0x100;
        pt.z = tiltZ;
        pt.y = rotY - 0x800;

        // Place it around the object, mirrored if the object faces left.
        if (obj->flags & POINT1_OBJ_MIRRORED)
        {
            t = obj->posX;
            offset = rotX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = t - offset;
        }
        else
        {
            t = obj->posX;
            offset = rotX;
            if (offset < 0)
            {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = t + offset;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, py, pz, 0);
        oam_place_points(cursor, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);

        // The first copy uses the sprite's own OAM rows, the rest take free ones.
        if (!cursorTaken)
        {
            pt.oam = gModelCtx->oamCur;
            cursorTaken = 1;
        }
    }
    if (cursorTaken)
    {
        gModelCtx->oamCur = pt.oam;
    }
    zoom += zoomSpeed;
    zoomSpeed = (zoomSpeed * 7) / 8;
    sprite->unk4 = 0x200;
    sprite->unk6 = 0x200;
    words = obj->data;
    *words++ = zoom;
    *words++ = zoomSpeed;
    *words = yaw;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset, shifted
// along x by a glide offset (the whole x offset is mirrored when flag 0x80 is set). The glide
// offset grows by a constant speed each frame. State in obj->data: the glide offset, its speed,
// then the piece's x, y, z.
void obj_glide_x_f958(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 glide;
    u32 speed;
    struct PartObj *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offX;
    s32 glideX;
    s32 base;
    s32 ofs;

    state = obj->data;
    glide = *state++;
    speed = *state++;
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
        glideX = offX + glide;
        pt.x = glideX;
        if (obj->flags & 0x80)
        {
            base = obj->posX;
            ofs = glideX;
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
            ofs = glideX;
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
    glide += speed;
    state = obj->data;
    *state++ = glide;
    *state = speed;
}

// One-point effect that shrinks: draws its sprite at the model's one point (8.8 fixed point
// offset from the object, mirrored when it faces left), and every frame the scale kept in
// obj->data drops by 0x20 (1/8) and becomes the sprite's X and Y scale.
void obj_sink_oam_fa68(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *words;
    u32 scale;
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

    // State: the scale word in obj->data, followed by the point.
    words = obj->data;
    scale = *words++;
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
    scale -= 0x20;
    rec->unk4 = scale;
    rec->unk6 = scale;
    words = obj->data;
    *words = scale;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored
// when the object is mirrored), then grows the sprite's scale by 4/256 each frame. State in
// obj->data: the scale, then the piece's x, y, z.
void obj_rise_oam_fb70(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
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
        if (obj->flags & POINT1_OBJ_MIRRORED)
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
    scale += 4;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state = scale;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// POINT1_OBJ_MIRRORED is set), pushed down by a fall distance that grows with a speed accelerating by
// half a pixel (0x80) per frame. State in obj->data: the fall distance, its speed, then the piece's x, y, z.
void obj_fall_accel_fc78(struct Point1Obj *obj)
{
    struct ModelPoint pt;
    u32 *state;
    u32 fall;
    u32 fallSpeed;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 offsetX;
    s32 pieceY;
    s32 offsetY;
    s32 base;
    s32 offset;

    state = obj->data;
    fall = *state++;
    fallSpeed = *state++;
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
        pieceY = *state++;
        pt.y = pieceY;
        pt.z = *state++;
        offsetY = pieceY + fall;
        pt.y = offsetY;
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
    fall += fallSpeed;
    fallSpeed += 0x80;
    state = obj->data;
    *state++ = fall;
    *state = fallSpeed;
}

/* FallObj.flags: the object faces left, so x offsets are mirrored. */
#define FALL_OBJ_MIRRORED 0x80

/*
 * Draws a sprite falling ever faster. obj->data holds a y offset, the fall speed and one x/y/z
 * point (24.8 fixed point): the point, shifted by the y offset, mirrored when the object is flipped
 * and offset by the object's position, is placed on screen through the camera. Afterwards the
 * y offset grows by the speed and the speed by 0x80 (half a pixel per frame).
 */
void obj_fall_accel_fd84(struct PointObj *obj)
{
    struct ModelPoint pt;
    s32 *data;
    s32 yOffset;
    s32 speed;
    u32 pieceCount;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 i;
    s32 srcX;
    s32 srcY;
    s32 pos;
    s32 offs;
    u32 cursorSaved;

    data = obj->data;
    yOffset = *data++;
    speed = *data++;
    pt.oam = obj->rec->model;
    pieceCount = block_flag_byte(obj->rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        srcX = *data++;
        pt.x = srcX;
        srcY = *data++;
        pt.y = srcY;
        pt.z = *data++;
        pt.y = srcY + yOffset;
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
    yOffset += speed;
    speed += 0x80;
    data = obj->data;
    *data++ = yOffset;
    *data = speed;
}

/*
 * Draws a sprite drifting sideways ever faster. obj->data holds a y offset, the drift speed and
 * one x/y/z point (24.8 fixed point): the point, shifted by the y offset, mirrored when the
 * object is flipped and offset by the object's position, is placed on screen through the camera.
 * Afterwards the drift speed grows by 8 and goes to rec->unkC as x speed (negated when flipped).
 */
void obj_rec_x_drift_fe90(struct PointObj *obj)
{
    struct ModelPoint pt;
    s32 *data;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 drift;
    s32 yOffset;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 srcY;
    s32 pos;
    s32 offs;

    data = obj->data;
    yOffset = *data++;
    drift = *data++;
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
        srcY = *data++;
        pt.y = srcY;
        pt.z = *data++;
        pt.y = srcY + yOffset;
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
    drift += 8;
    rec->unkC = (obj->flags & 0x80) ? -drift << 8 : drift << 8;
    data = obj->data;
    *data++ = yOffset;
    *data = drift;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// FALL_OBJ_MIRRORED is set), pushed down by a fall distance that grows with a speed accelerating by
// half a pixel (0x80) per frame. State in obj->data: the fall distance, its speed, then the piece's x, y, z.
void obj_fall_accel_ffc0(struct PointObj *obj)
{
    struct ModelPoint pt;
    s32 *state;
    s32 fall;
    s32 fallSpeed;
    u32 attr;
    s32 *py;
    s32 *pz;
    struct OamNode **pmodel;
    s32 piece;
    s32 offsetX;
    s32 offsetY;
    s32 base;
    s32 offset;
    u32 modelSaved;

    state = obj->data;
    fall = *state++;
    fallSpeed = *state++;
    pt.oam = obj->rec->model;
    attr = block_flag_byte(obj->rec);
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
        pt.y = offsetY + fall;
        if (obj->flags & FALL_OBJ_MIRRORED)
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
    fall += fallSpeed;
    fallSpeed += 0x80;
    state = obj->data;
    *state++ = fall;
    *state = fallSpeed;
}

/*
 * Same as obj_fall_accel_fd84: draws a sprite falling ever faster. obj->data holds a y offset,
 * the fall speed and one x/y/z point (24.8 fixed point): the point, shifted by the y offset,
 * mirrored when the object is flipped and offset by the object's position, is placed on screen
 * through the camera. Afterwards the y offset grows by the speed and the speed by 0x80.
 */
void obj_fall_accel_00cc(struct PointObj *obj)
{
    struct ModelPoint pt;
    s32 *data;
    s32 yOffset;
    s32 speed;
    u32 pieceCount;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 i;
    s32 srcX;
    s32 srcY;
    s32 pos;
    s32 offs;
    u32 cursorSaved;

    data = obj->data;
    yOffset = *data++;
    speed = *data++;
    pt.oam = obj->rec->model;
    pieceCount = block_flag_byte(obj->rec);
    cursorSaved = 0;
    oam_list_rows_b(pt.oam, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.oam;
    for (i = 0; i < 1; i++)
    {
        srcX = *data++;
        pt.x = srcX;
        srcY = *data++;
        pt.y = srcY;
        pt.z = *data++;
        pt.y = srcY + yOffset;
        if (obj->flags & FALL_OBJ_MIRRORED)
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
    yOffset += speed;
    speed += 0x80;
    data = obj->data;
    *data++ = yOffset;
    *data = speed;
}

/*
 * Same as obj_rec_x_drift_fe90: draws a sprite drifting sideways ever faster. obj->data holds a
 * y offset, the drift speed and one x/y/z point (24.8 fixed point): the point, shifted by the
 * y offset, mirrored when the object is flipped and offset by the object's position, is placed
 * on screen through the camera. Afterwards the drift speed grows by 8 and goes to rec->unkC as
 * x speed (negated when flipped).
 */
void obj_rec_x_drift_01d8(struct PointObj *obj)
{
    struct ModelPoint pt;
    s32 *data;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 drift;
    s32 yOffset;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 srcY;
    s32 pos;
    s32 offs;

    data = obj->data;
    yOffset = *data++;
    drift = *data++;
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
        srcY = *data++;
        pt.y = srcY;
        pt.z = *data++;
        pt.y = srcY + yOffset;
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
    drift += 8;
    rec->unkC = (obj->flags & 0x80) ? -drift << 8 : drift << 8;
    data = obj->data;
    *data++ = yOffset;
    *data = drift;
}

/*
 * Draws a spinning burst of 8 sprites. obj->data holds the burst's scale, scale velocity and
 * spin angle, then 8 x/y/z points. Each point is scaled by scale/256, rotated about the
 * vertical axis by the spin angle, tilted by a fixed angle (12/256 of a turn), raised by 8 px,
 * mirrored when the object is flipped, offset by the object's position and placed on screen
 * through the camera. Afterwards the burst grows by its velocity (which decays by 7/8) and spins on.
 */
void obj_zoom_spin8_0308(struct PointObj *obj)
{
    s16 *cosEntry;
    s16 *sinEntry;
    struct ModelPoint pt;
    struct PartObj *rec;
    s32 scale;
    s32 scaleVel;
    s32 spin;
    u32 *data;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 angleIdx;
    s32 tmp;
    s32 offs;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    spin = *data++;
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

        /* spin about the vertical axis */
        ry = sz;
        angleIdx = spin & 0xFF;
        cosEntry = &gCosineTable[angleIdx];
        ry = ry * (*cosEntry / 0x40);
        sinEntry = &gSineTable[angleIdx];
        rz = (ry - (*sinEntry / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosEntry / 0x40) + (*sinEntry / 0x40) * sz) / 0x100;
        pt.x = rx;

        /* fixed tilt towards the camera */
        tmp = sy;
        tmp = tmp * (gCosineTable[12] / 0x40);
        ry = (tmp - (gSineTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * sy)) / 0x100;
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
    spin += 0x12;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/*
 * Draws a spinning burst of 8 sprites. obj->data holds the burst's scale, scale velocity and
 * spin angle, then 8 x/y/z points. Each point is scaled by scale/256, rotated about the
 * vertical axis by the spin angle, tilted by a fixed angle (12/256 of a turn), mirrored when
 * the object is flipped, offset by the object's position and placed on screen through the
 * camera. Afterwards the burst grows by its velocity (which decays by 7/8) and spins on.
 */
void obj_zoom_spin8_0578(struct PointObj *obj)
{
    s16 *cosEntry;
    s16 *sinEntry;
    struct ModelPoint pt;
    s32 scale;
    s32 scaleVel;
    s32 spin;
    struct PartObj *rec;
    u32 *data;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    struct OamNode **cursor;
    s32 srcX;
    s32 sx;
    s32 sy;
    s32 sz;
    s32 rx;
    s32 ry;
    s32 rz;
    s32 angleIdx;
    s32 tmp;
    s32 offs;

    data = obj->data;
    scale = *data++;
    scaleVel = *data++;
    spin = *data++;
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

        /* spin about the vertical axis */
        ry = sz;
        angleIdx = spin & 0xFF;
        cosEntry = &gCosineTable[angleIdx];
        ry = ry * (*cosEntry / 0x40);
        sinEntry = &gSineTable[angleIdx];
        rz = (ry - (*sinEntry / 0x40) * sx) / 0x100;
        pt.z = rz;
        rx = (sx * (*cosEntry / 0x40) + (*sinEntry / 0x40) * sz) / 0x100;
        pt.x = rx;

        /* fixed tilt towards the camera */
        tmp = sy;
        tmp = tmp * (gCosineTable[12] / 0x40);
        ry = (tmp - (gSineTable[12] / 0x40) * rz) / 0x100;
        pt.y = ry;
        pt.z = ((rz * (gCosineTable[12] / 0x40)) + ((gSineTable[12] / 0x40) * sy)) / 0x100;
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
    spin += 0x12;
    rec->unk4 = 0x180;
    rec->unk6 = 0x180;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = spin;
}

/* Effect update: draws 8 pieces that spread out (scale grows by a speed that slows to 7/8 each frame),
   spin around the vertical axis, are tilted by a fixed angle (12/256) and drawn 8 px higher;
   state is 3 words in obj->data (scale, scale speed, yaw). */
void obj_zoom_spin8_07fc(struct PointObj *obj)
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
    yaw += 0x12;
    rec->unk4 = 0x200;
    rec->unk6 = 0x200;
    state = obj->data;
    *state++ = scale;
    *state++ = scaleSpeed;
    *state = yaw;
}
