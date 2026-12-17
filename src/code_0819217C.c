#include "global.h"

#include "point1_obj.h"
#include "ram_routines.h"
#include "effect/point_model_rem_step.h"
#include "effect/point_model_turn_step.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"

/*
 * Effect update: four sprites whose offsets (8.8 fixed point) are scaled by a
 * fixed zoom, rotated by a yaw that turns 3 steps per frame and a fixed pitch
 * (angle 64), then drawn around the object (mirrored in X when flag 0x80 is
 * set). The stored zoom velocity is kept but not applied.
 */
void obj_spin_model4_minus3(struct Point1Obj *obj)
{
    struct Point1Local pt;
    s32 zoom;
    s32 zoomVel;
    s32 yaw;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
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
    pt.model = rec->model;
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 4; i++) {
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

        if (obj->flags & 0x80) {
            tmp = obj->posX;
            ofs = yawX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = tmp - ofs;
        } else {
            tmp = obj->posX;
            ofs = yawX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = tmp + ofs;
        }
        pt.y = obj->posY + pt.y / 0x100;
        pt.z = obj->posZ + pt.z / 0x100;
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
    struct Point1Local pt;
    s32 scale;
    s32 scaleSpeed;
    s32 spin;
    u32 attr;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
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
    pt.model = rec->model;
    attr = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, attr);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    /* each piece: its offset (x, y, z) follows the state words */
    for (piece = 0; piece < 4; piece++) {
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
    struct Point1Local pt;
    u32 *state;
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
    s32 spriteScale;
    s32 shrinkSpeed;

    state = obj->data;
    spriteScale = *state++;
    shrinkSpeed = *state++;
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
    struct Point1Local pt;
    u32 *state;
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
    s32 spriteScale;
    s32 shrinkSpeed;

    state = obj->data;
    spriteScale = *state++;
    shrinkSpeed = *state++;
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
    spriteScale -= shrinkSpeed;
    shrinkSpeed = (shrinkSpeed * 15) / 16;
    rec->unk4 = spriteScale;
    rec->unk6 = spriteScale;
    state = obj->data;
    *state++ = spriteScale;
    *state = shrinkSpeed;
}
