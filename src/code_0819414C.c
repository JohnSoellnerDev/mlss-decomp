#include "global.h"
#include "struct/model_ctx.h"
#include "struct/obj_record.h"
#include "struct/point1_obj.h"
#include "struct/point1_local.h"
#include "effect/point_model_sum_rem.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"

extern struct ModelCtx *gModelCtx;
extern s16 gSineTable[];
extern s16 gCosineTable[];


void obj_zoom_model6_rem140(struct Point1Obj *obj)
{
    struct Point1Local l;
    struct ObjRecord *rec;
    s32 zoom;
    s32 step;
    s32 rem;
    u32 *words;
    u32 h;
    u32 saved;
    s32 i;
    s32 *p1;
    s32 *p2;
    u32 *pslot;
    s32 base;
    s32 y1;
    s32 t;
    s32 pos;
    s32 x1;
    s32 vx;
    s32 y2;
    s32 z1;
    s32 prod;

    words = obj->data;
    zoom = *words++;
    step = *words++;
    rem = *words++;
    rec = obj->rec;
    l.model = rec->model;
    h = block_flag_byte((struct PartObj *)rec);
    saved = 0;
    oam_list_rows_b((struct OamRow *)l.model, h);
    p1 = &l.y;
    p2 = &l.z;
    pslot = &l.model;
    for (i = 0; i < 6; i++) {
        vx = *words++;
        l.x = vx;
        l.y = *words++;
        l.z = *words++;
        x1 = (vx * zoom) / 0x100;
        l.x = x1;
        y1 = (l.y * zoom) / 0x100;
        l.y = y1;
        z1 = (l.z * zoom) / 0x100;
        l.z = z1;
        t = l.y;
        prod = t * (gCosineTable[64] / 0x40);
        t = 0;
        y2 = (prod - (gSineTable[64] / 0x40) * z1) / 0x100;
        l.y = y2;
        l.z = ((z1 * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * y1)) / 0x100;
        if (obj->flags & 0x80) {
            base = obj->posX;
            pos = x1;
            if (pos < 0)
                pos += 0xFF;
            pos >>= 8;
            l.x = base - pos;
        } else {
            base = obj->posX;
            pos = x1;
            if (pos < 0)
                pos += 0xFF;
            pos >>= 8;
            l.x = base + pos;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera((u32)(&l.x), (u32)p1, (u32)p2, 0);
        oam_place_points(pslot, h, l.x, l.y, l.z << 14, 0, 0);
        if (!saved) {
            l.model = gModelCtx->model;
            saved = 1;
        }
        t = 0;
    }
    if (saved)
        gModelCtx->model = l.model;
    zoom += step;
    step = (step * 3) / 4;
    rem++;
    rec->unk4 = 0x140 - rem;
    rec->unk6 = 0x140 - rem;
    words = obj->data;
    *words++ = zoom;
    *words++ = step;
    *words = rem;
}

void obj_zoom_model6_rem168(struct Point1Obj *obj)
{
    struct Point1Local l;
    struct ObjRecord *rec;
    s32 zoom;
    s32 step;
    s32 rem;
    u32 *words;
    u32 h;
    u32 saved;
    s32 i;
    s32 *p1;
    s32 *p2;
    u32 *pslot;
    s32 base;
    s32 y1;
    s32 t;
    s32 pos;
    s32 x1;
    s32 vx;
    s32 y2;
    s32 z1;
    s32 prod;

    words = obj->data;
    zoom = *words++;
    step = *words++;
    rem = *words++;
    rec = obj->rec;
    l.model = rec->model;
    h = block_flag_byte((struct PartObj *)rec);
    saved = 0;
    oam_list_rows_b((struct OamRow *)l.model, h);
    p1 = &l.y;
    p2 = &l.z;
    pslot = &l.model;
    for (i = 0; i < 6; i++) {
        vx = *words++;
        l.x = vx;
        l.y = *words++;
        l.z = *words++;
        x1 = (vx * zoom) / 0x100;
        l.x = x1;
        y1 = (l.y * zoom) / 0x100;
        l.y = y1;
        z1 = (l.z * zoom) / 0x100;
        l.z = z1;
        t = l.y;
        prod = t * (gCosineTable[64] / 0x40);
        t = 0;
        y2 = (prod - (gSineTable[64] / 0x40) * z1) / 0x100;
        l.y = y2;
        l.z = ((z1 * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * y1)) / 0x100;
        if (obj->flags & 0x80) {
            base = obj->posX;
            pos = x1;
            if (pos < 0)
                pos += 0xFF;
            pos >>= 8;
            l.x = base - pos;
        } else {
            base = obj->posX;
            pos = x1;
            if (pos < 0)
                pos += 0xFF;
            pos >>= 8;
            l.x = base + pos;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera((u32)(&l.x), (u32)p1, (u32)p2, 0);
        oam_place_points(pslot, h, l.x, l.y, l.z << 14, 0, 0);
        if (!saved) {
            l.model = gModelCtx->model;
            saved = 1;
        }
        t = 0;
    }
    if (saved)
        gModelCtx->model = l.model;
    zoom += step;
    step = (step * 3) / 4;
    rem++;
    rec->unk4 = 0x168 - rem;
    rec->unk6 = 0x168 - rem;
    words = obj->data;
    *words++ = zoom;
    *words++ = step;
    *words = rem;
}

void obj_zoom_model6_rem190(struct Point1Obj *obj)
{
    struct Point1Local l;
    struct ObjRecord *rec;
    s32 zoom;
    s32 step;
    s32 rem;
    u32 *words;
    u32 h;
    u32 saved;
    s32 i;
    s32 *p1;
    s32 *p2;
    u32 *pslot;
    s32 base;
    s32 y1;
    s32 t;
    s32 pos;
    s32 x1;
    s32 vx;
    s32 y2;
    s32 z1;
    s32 prod;

    words = obj->data;
    zoom = *words++;
    step = *words++;
    rem = *words++;
    rec = obj->rec;
    l.model = rec->model;
    h = block_flag_byte((struct PartObj *)rec);
    saved = 0;
    oam_list_rows_b((struct OamRow *)l.model, h);
    p1 = &l.y;
    p2 = &l.z;
    pslot = &l.model;
    for (i = 0; i < 6; i++) {
        vx = *words++;
        l.x = vx;
        l.y = *words++;
        l.z = *words++;
        x1 = (vx * zoom) / 0x100;
        l.x = x1;
        y1 = (l.y * zoom) / 0x100;
        l.y = y1;
        z1 = (l.z * zoom) / 0x100;
        l.z = z1;
        t = l.y;
        prod = t * (gCosineTable[64] / 0x40);
        t = 0;
        y2 = (prod - (gSineTable[64] / 0x40) * z1) / 0x100;
        l.y = y2;
        l.z = ((z1 * (gCosineTable[64] / 0x40)) + ((gSineTable[64] / 0x40) * y1)) / 0x100;
        if (obj->flags & 0x80) {
            base = obj->posX;
            pos = x1;
            if (pos < 0)
                pos += 0xFF;
            pos >>= 8;
            l.x = base - pos;
        } else {
            base = obj->posX;
            pos = x1;
            if (pos < 0)
                pos += 0xFF;
            pos >>= 8;
            l.x = base + pos;
        }
        l.y = obj->posY + l.y / 0x100;
        l.z = obj->posZ + l.z / 0x100;
        offset_words_camera((u32)(&l.x), (u32)p1, (u32)p2, 0);
        oam_place_points(pslot, h, l.x, l.y, l.z << 14, 0, 0);
        if (!saved) {
            l.model = gModelCtx->model;
            saved = 1;
        }
        t = 0;
    }
    if (saved)
        gModelCtx->model = l.model;
    zoom += step;
    step = (step * 3) / 4;
    rem++;
    rec->unk4 = 0x190 - rem;
    rec->unk6 = 0x190 - rem;
    words = obj->data;
    *words++ = zoom;
    *words++ = step;
    *words = rem;
}
