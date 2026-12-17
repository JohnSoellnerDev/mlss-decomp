#include "global.h"
#include "ram_routines.h"
#include "struct/model_ctx.h"
#include "struct/obj_record.h"
#include "effect/point_model_drift_grow.h"
#include "effect/point_model_drift_hop.h"
#include "effect/point_model_swing_spin.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"

struct PointObj
{
    u8 filler0[8];
    struct ObjRecord *rec;
    u32 *data;
    u8 filler10[2];
    s16 posX;
    s16 posY;
    s16 posZ;
    u8 filler18[3];
    u8 flags;
};

/* PointObj.flags: the object faces left, so x offsets and angles are mirrored. */
#define POINT_OBJ_MIRRORED 0x80

struct PointLocal
{
    s32 x;
    s32 y;
    s32 z;
    u32 model;
};

extern struct ModelCtx *gModelCtx;


// One point that falls and spins backwards: its x/y offset (8.8) grows by its speed every frame,
// gravity adds 0x20 to the y speed, and the sprite turns -6/256 of a turn per frame (the other way
// when mirrored by flags bit 7). State in obj->data: offX, velX, offY, velY, angle, then the
// point's x, y, z.
void obj_fall_spin_point_a(struct PointObj *obj)
{
    struct PointLocal pt;
    s32 velX;
    s32 velY;
    struct ObjRecord *rec;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offX;
    s32 offY;
    s32 angle;
    u32 rows;
    u32 *state;
    s32 srcX;
    s32 base;
    s32 whole;

    state = obj->data;
    offX = *state++;
    velX = *state++;
    offY = *state++;
    velY = *state++;
    angle = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    rows = block_flag_byte((struct PartObj *)rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, rows);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 1; i++) {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        srcX += offX;
        pt.x = srcX;
        pt.y += offY;
        /* 8.8 offsets to whole pixels around the object; bit 7: mirrored in x */
        if (obj->flags & 0x80) {
            base = obj->posX;
            whole = srcX;
            if (whole < 0) {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = base - whole;
        } else {
            base = obj->posX;
            whole = srcX;
            if (whole < 0) {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = base + whole;
        }
        base = obj->posY;
        whole = pt.y;
        if (whole < 0) {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.y = base + whole;
        base = obj->posZ;
        whole = pt.z;
        if (whole < 0) {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.z = base + whole;
        offset_words_camera((u32)(&pt.x), (u32)py, (u32)pz, 0);
        oam_place_points(pmodel, rows, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    offX += velX;
    offY += velY;
    velY += 0x20;
    angle += -6;
    rec->unkC = ((obj->flags & 0x80) ? -angle : angle) << 8;
    state = obj->data;
    *state++ = offX;
    *state++ = velX;
    *state++ = offY;
    *state++ = velY;
    *state = angle;
}

// One point that falls and spins forwards: like obj_fall_spin_point_a, its x/y offset (8.8) grows
// by its speed every frame and gravity adds 0x20 to the y speed, but the sprite turns +6/256 of a
// turn per frame (the other way when mirrored). State in obj->data: offX, velX, offY, velY, angle,
// then the point's x, y, z.
void obj_fall_spin_point_b(struct PointObj *obj)
{
    struct PointLocal pt;
    s32 velX;
    s32 velY;
    struct ObjRecord *rec;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offX;
    s32 offY;
    s32 angle;
    u32 rows;
    u32 *state;
    s32 srcX;
    s32 base;
    s32 whole;

    state = obj->data;
    offX = *state++;
    velX = *state++;
    offY = *state++;
    velY = *state++;
    angle = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    rows = block_flag_byte((struct PartObj *)rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, rows);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (i = 0; i < 1; i++) {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        srcX += offX;
        pt.x = srcX;
        pt.y += offY;
        /* 8.8 offsets to whole pixels around the object, mirrored in x when it faces left */
        if (obj->flags & POINT_OBJ_MIRRORED) {
            base = obj->posX;
            whole = srcX;
            if (whole < 0) {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = base - whole;
        } else {
            base = obj->posX;
            whole = srcX;
            if (whole < 0) {
                whole += 0xFF;
            }
            whole >>= 8;
            pt.x = base + whole;
        }
        base = obj->posY;
        whole = pt.y;
        if (whole < 0) {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.y = base + whole;
        base = obj->posZ;
        whole = pt.z;
        if (whole < 0) {
            whole += 0xFF;
        }
        whole >>= 8;
        pt.z = base + whole;
        offset_words_camera((u32)(&pt.x), (u32)py, (u32)pz, 0);
        oam_place_points(pmodel, rows, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    offX += velX;
    offY += velY;
    velY += 0x20;
    angle += 6;
    rec->unkC = ((obj->flags & POINT_OBJ_MIRRORED) ? -angle : angle) << 8;
    state = obj->data;
    *state++ = offX;
    *state++ = velX;
    *state++ = offY;
    *state++ = velY;
    *state = angle;
}

// One point that slides along y at a constant speed: its y offset (8.8) grows by the speed every frame,
// the x offset is mirrored when the object faces left, and the sprite is sized 0.75 x 1.5 (0xC0 x 0x180).
// State in obj->data: offY, speedY, then the point's x, y, z.
void obj_slide_speed_point(struct PointObj *obj)
{
    struct PointLocal pt;
    u32 speedY;
    u32 offY;
    u32 *state;
    struct ObjRecord *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 piece;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 srcX;
    s32 pos;
    s32 t;

    state = obj->data;
    offY = *state++;
    speedY = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    rowCount = block_flag_byte((struct PartObj *)rec);
    modelSaved = 0;
    oam_list_rows_b((struct OamRow *)pt.model, rowCount);
    py = &pt.y;
    pz = &pt.z;
    pmodel = &pt.model;
    for (piece = 0; piece < 1; piece++) {
        srcX = *state++;
        pt.x = srcX;
        pt.y = *state++;
        pt.z = *state++;
        pt.y += offY;
        if (obj->flags & POINT_OBJ_MIRRORED) {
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
        offset_words_camera((u32)(&pt.x), (u32)py, (u32)pz, 0);
        oam_place_points(pmodel, rowCount, pt.x, pt.y, pt.z << 14, 0, 0);
        if (!modelSaved) {
            pt.model = gModelCtx->model;
            modelSaved = 1;
        }
    }
    if (modelSaved) {
        gModelCtx->model = pt.model;
    }
    offY += speedY;
    rec->unk4 = 0xC0;
    rec->unk6 = 0x180;
    state = obj->data;
    *state++ = offY;
    *state = speedY;
}
