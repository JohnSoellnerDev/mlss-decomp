#include "point1_obj.h"
#include "ram_routines.h"
#include "effect/point_model_accel_tilt.h"
#include "effect/point_model_drift_fixed.h"
#include "effect/point_model_tilt_zoom.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_objects.h"
#include "gfx/sprite_list.h"

// Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when flag
// 0x80 is set), raised by 12 px and moved 1 px in z, and shrinks the sprite by 0x20/256 per frame. State in
// obj->data: the sprite scale, then the piece's x, y, z.
void obj_point_shrink_cb70(struct Point1Obj *obj)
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
    s32 offsetX;
    s32 offsetZ;
    s32 base;
    s32 offset;
    u32 spriteScale;

    state = obj->data;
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
        offsetX = *state++;
        pt.x = offsetX;
        pt.y = *state++;
        offsetZ = *state++;
        pt.y -= 0xC00;
        pt.z = offsetZ - 0x100;
        if (obj->flags & POINT1_OBJ_MIRRORED) {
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
    spriteScale -= 0x20;
    rec->unk4 = spriteScale;
    rec->unk6 = spriteScale;
    state = obj->data;
    *state = spriteScale;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   POINT1_OBJ_MIRRORED is set), at a fixed 0xA0/0x100 scale. obj->data holds an extra x offset, which
   slides the piece left by half a pixel (0x80) each frame, then the piece's offset (x, y, z). */
void obj_point_slide_x_oam_a0_cc8c(struct Point1Obj *obj)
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
    s32 slide;
    s32 slidX;

    state = obj->data;
    slide = *state++;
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
        slidX = offX + slide;
        pt.x = slidX;
        if (obj->flags & POINT1_OBJ_MIRRORED) {
            base = obj->posX;
            ofs = slidX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base - ofs;
        } else {
            base = obj->posX;
            ofs = slidX;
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
    slide -= 0x80;
    rec->unk4 = 0xA0;
    rec->unk6 = 0xA0;
    state = obj->data;
    *state = slide;
}

/* Effect update: draws one sprite piece at the object's position plus its 8.8 offset (x mirrored when
   POINT1_OBJ_MIRRORED is set), at a fixed 0x160/0x100 scale. obj->data holds an extra x offset, which
   slides the piece left by half a pixel (0x80) each frame, then the piece's offset (x, y, z). */
void obj_point_slide_x_oam_160_cd9c(struct Point1Obj *obj)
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
    s32 slide;
    s32 slidX;

    state = obj->data;
    slide = *state++;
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
        slidX = offX + slide;
        pt.x = slidX;
        if (obj->flags & POINT1_OBJ_MIRRORED) {
            base = obj->posX;
            ofs = slidX;
            if (ofs < 0) {
                ofs += 0xFF;
            }
            ofs >>= 8;
            pt.x = base - ofs;
        } else {
            base = obj->posX;
            ofs = slidX;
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
    slide -= 0x80;
    rec->unk4 = 0x160;
    rec->unk6 = 0x160;
    state = obj->data;
    *state = slide;
}

