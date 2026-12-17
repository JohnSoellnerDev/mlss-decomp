#include "global.h"
#include "struct/model_ctx.h"
#include "struct/obj_record.h"
#include "struct/point1_obj.h"
#include "struct/point1_local.h"
#include "effect/particle_points.h"
#include "effect/point_model_accel_tilt.h"
#include "effect/point_model_basic.h"
#include "effect/point_model_bounce_turn.h"
#include "effect/point_model_drift_fixed.h"
#include "effect/point_model_glide_sink.h"
#include "effect/point_model_shrink_oam.h"
#include "effect/point_model_tilt_zoom.h"
#include "effect/point_model_turn_rem6.h"
#include "effect/point_model_zoom_accel.h"
#include "effect/point_model_zoom_fall.h"
#include "gfx/model_parts.h"
#include "gfx/sprite_list.h"
#include "gfx/sprite_objects.h"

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
extern const u8 gUnk_085062C8[];
extern const u8 gUnk_08506494[];
extern const u8 gUnk_08506498[];
extern const u8 gUnk_085065F4[];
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

extern struct ModelCtx *gModelCtx;

/*
 * Effect update: draws one sprite at its 8.8 fixed-point offset from the object (mirrored in X
 * when flag 0x80 is set) and shrinks it: the scale (rec->unk4/unk6, 0x100 = 1.0) drops by a step
 * that eases off to 31/32 of itself each frame. State in obj->data: scale, step, then the
 * sprite's offset (x, y, z).
 */
void obj_point1_zoom_step31_ead4(struct Point1Obj *obj)
{
    struct Point1Local pt;
    u32 *state;
    struct ObjRecord *rec;
    u32 rowCount;
    u32 modelSaved;
    s32 i;
    s32 *py;
    s32 *pz;
    u32 *pmodel;
    s32 offX;
    s32 base;
    s32 ofs;
    s32 scale;
    s32 step;

    state = obj->data;
    scale = *state++;
    step = *state++;
    rec = obj->rec;
    pt.model = rec->model;
    rowCount = block_flag_byte((struct PartObj *)rec);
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
    scale -= step;
    step = (step * 31) / 32;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state++ = scale;
    *state = step;
}
