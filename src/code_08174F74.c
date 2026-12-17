#include "global.h"

#include "point1_obj.h"
#include "effect/point_model_shrink_oam.h"
#include "effect/point_model_zoom_grow_spin.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"

extern s16 gSineTable[];
extern s16 gCosineTable[];

#define OBJ_FLAG_FLIP_X 0x80 /* the piece offsets are mirrored in x */
#define TILT_ANGLE 16       /* the tilt around the x axis, in 1/256 turns */
#define TURN_ANGLE 48       /* the turn around the z axis, in 1/256 turns */

/* Effect update: draws one sprite piece at the object's position plus an 8.8 fixed point offset (x mirrored
   when flag 0x80 is set) and shrinks the sprite from 1.5x by 1/256 per frame. obj->data holds the age,
   then the piece's offset (x, y, z). */
void obj_point_shrink180_4f74(struct Point1Obj *obj)
{
    struct Point1Local pt;
    u32 *state;
    u32 age;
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
    age = *state++;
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
    struct Point1Local pt;
    u32 *state;
    u32 frames;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offsetX;
    s32 base;
    s32 offset;

    state = obj->data;
    frames = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 1; piece++) {
        offsetX = *state++;
        pt.x = offsetX;
        pt.y = *state++;
        pt.z = *state++;
        if (obj->flags & 0x80) {
            base = obj->posX;
            offset = offsetX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = base - offset;
        } else {
            base = obj->posX;
            offset = offsetX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = base + offset;
        }
        base = obj->posY;
        offset = pt.y;
        if (offset < 0) {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = base + offset;
        base = obj->posZ;
        offset = pt.z;
        if (offset < 0) {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = base + offset;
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
    struct Point1Local pt;
    u32 *data;
    u32 frame;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *cursor;
    s32 srcX;
    s32 base;
    s32 offs;

    data = obj->data;
    frame = *data++;
    rec = obj->rec;
    pt.model = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.model;
    for (i = 0; i < 1; i++) {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80) {
            base = obj->posX;
            offs = srcX;
            if (offs < 0) {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base - offs;
        } else {
            base = obj->posX;
            offs = srcX;
            if (offs < 0) {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base + offs;
        }
        base = obj->posY;
        offs = pt.y;
        if (offs < 0) {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.y = base + offs;
        base = obj->posZ;
        offs = pt.z;
        if (offs < 0) {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.z = base + offs;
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
    struct Point1Local pt;
    u32 *state;
    u32 age;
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
    age = *state++;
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
    struct Point1Local pt;
    u32 *state;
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
}

/*
 * Draws 1 sprite. obj->data holds a frame count, then one x/y/z point (8.8 fixed) that is mirrored
 * when the object is flipped, offset by the object's position and placed on screen through the
 * camera. Each frame the count goes up and the record's unk4/unk6 (x/y size) are set to
 * 0x180 - count and 0x100 - count, so the sprite shrinks from a wide start.
 */
void obj_point_shrink_wide_54b8(struct Point1Obj *obj)
{
    struct Point1Local pt;
    u32 *data;
    u32 frame;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *cursor;
    s32 srcX;
    s32 base;
    s32 offs;

    data = obj->data;
    frame = *data++;
    rec = obj->rec;
    pt.model = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.model;
    for (i = 0; i < 1; i++) {
        srcX = *data++;
        pt.x = srcX;
        pt.y = *data++;
        pt.z = *data++;
        if (obj->flags & 0x80) {
            base = obj->posX;
            offs = srcX;
            if (offs < 0) {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base - offs;
        } else {
            base = obj->posX;
            offs = srcX;
            if (offs < 0) {
                offs += 0xFF;
            }
            offs >>= 8;
            pt.x = base + offs;
        }
        base = obj->posY;
        offs = pt.y;
        if (offs < 0) {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.y = base + offs;
        base = obj->posZ;
        offs = pt.z;
        if (offs < 0) {
            offs += 0xFF;
        }
        offs >>= 8;
        pt.z = base + offs;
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
    struct Point1Local pt;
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
    u32 *pmodel;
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
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 4; piece++) {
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

        if (obj->flags & OBJ_FLAG_FLIP_X) {
            tmp = obj->posX;
            offsetX = turnX;
            if (offsetX < 0) {
                offsetX += 0xFF;
            }
            offsetX >>= 8;
            pt.x = tmp - offsetX;
        } else {
            tmp = obj->posX;
            offsetX = turnX;
            if (offsetX < 0) {
                offsetX += 0xFF;
            }
            offsetX >>= 8;
            pt.x = tmp + offsetX;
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
    struct Point1Local pt;
    s32 scale;
    s32 scaleVel;
    s32 angle;
    struct PartObj *rec;
    u32 pieceCount;
    u32 cursorSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *cursor;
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
    pt.model = rec->model;
    pieceCount = block_flag_byte(rec);
    cursorSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, pieceCount);
    py = &pt.y;
    pz = &pt.z;
    cursor = &pt.model;
    for (i = 0; i < 6; i++) {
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
    scaleVel = (scaleVel * 3) / 4;
    angle += 3;
    data = obj->data;
    *data++ = scale;
    *data++ = scaleVel;
    *data = angle;
}

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
// flag 0x80 is set) and shrinks the sprite from 1:1 by one more 1/256 step each frame (scale
// 0x100 - frames). State in obj->data: the frame count, then the piece's x, y, z.
void obj_point_shrink_5b20(struct Point1Obj *obj)
{
    struct Point1Local pt;
    u32 *state;
    u32 frames;
    struct PartObj *rec;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offsetX;
    s32 base;
    s32 offset;

    state = obj->data;
    frames = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 1; piece++) {
        offsetX = *state++;
        pt.x = offsetX;
        pt.y = *state++;
        pt.z = *state++;
        if (obj->flags & 0x80) {
            base = obj->posX;
            offset = offsetX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = base - offset;
        } else {
            base = obj->posX;
            offset = offsetX;
            if (offset < 0) {
                offset += 0xFF;
            }
            offset >>= 8;
            pt.x = base + offset;
        }
        base = obj->posY;
        offset = pt.y;
        if (offset < 0) {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.y = base + offset;
        base = obj->posZ;
        offset = pt.z;
        if (offset < 0) {
            offset += 0xFF;
        }
        offset >>= 8;
        pt.z = base + offset;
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
    struct Point1Local pt;
    u32 *state;
    u32 age;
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
    age = *state++;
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
    struct Point1Local pt;
    u32 *state;
    u32 age;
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
    age = *state++;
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
    struct Point1Local pt;
    u32 *state;
    u32 age;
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
    age = *state++;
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
    struct Point1Local pt;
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
    u32 *pmodelOut;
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
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    pyOut = &pt.y;
    pzOut = &pt.z;
    pmodelOut = &pt.model;
    for (piece = 0; piece < 5; piece++) {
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

        if (obj->flags & 0x80) {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0) {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t - dxPix;
        } else {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0) {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t + dxPix;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, pyOut, pzOut, 0);
        oam_place_points(pmodelOut, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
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
    struct Point1Local pt;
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
    u32 *pmodelOut;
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
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    pyOut = &pt.y;
    pzOut = &pt.z;
    pmodelOut = &pt.model;
    for (piece = 0; piece < 5; piece++) {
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

        if (obj->flags & 0x80) {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0) {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t - dxPix;
        } else {
            t = obj->posX;
            dxPix = x2;
            if (dxPix < 0) {
                dxPix += 0xFF;
            }
            dxPix >>= 8;
            pt.x = t + dxPix;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
        offset_words_camera(&pt.x, pyOut, pzOut, 0);
        oam_place_points(pmodelOut, attr, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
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
    struct Point1Local pt;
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
    u32 *pmodel;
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
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 5; piece++) {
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

        if (obj->flags & OBJ_FLAG_FLIP_X) {
            tmp = obj->posX;
            offsetX = turnX;
            if (offsetX < 0) {
                offsetX += 0xFF;
            }
            offsetX >>= 8;
            pt.x = tmp - offsetX;
        } else {
            tmp = obj->posX;
            offsetX = turnX;
            if (offsetX < 0) {
                offsetX += 0xFF;
            }
            offsetX >>= 8;
            pt.x = tmp + offsetX;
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
