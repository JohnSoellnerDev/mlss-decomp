#include "global.h"

// Spawns a point-model object. Parameters 5 to 13 are passed on the stack as one block:
// callback, attribute, mode, a zero word, point count, two flag words, start data, count.
void fx_obj_spawn(u32 x, u32 y, u32 z, u32 type, void (*callback)(void), u32 attr, u32 mode,
                  u32 unk0C, u32 points, u32 flagA, u32 flagB, const void *table, u32 count);

extern void obj_accel_tilt5_f4e4(void);
extern void obj_accel_tilt9_e2c4(void);
extern void obj_accel_tilt9_e4f0(void);
extern void obj_angle_zoom4_e71c(void);
extern void obj_angle_zoom4_e998(void);
extern void obj_angle_zoom8_ec14(void);
extern void obj_drift_point_ceac(void);
extern void obj_drift_point_cfe0(void);
extern void obj_drift_point_d114(void);
extern void obj_drift_point_d248(void);
extern void obj_drift_point_f2a4(void);
extern void obj_drift_point_f3c4(void);
extern void obj_drift_x_point_d37c(void);
extern void obj_fall_accel_fc78(void);
extern void obj_fixed_point_de6c(void);
extern void obj_fixed_point_df7c(void);
extern void obj_glide_x_f958(void);
extern void obj_model5_zoom_drop_af10(void);
extern void obj_model5_zoom_fall_oam_b0e0(void);
extern void obj_model8_zoom_c07c(void);
extern void obj_model8_zoom_c274(void);
extern void obj_model8_zoom_c46c(void);
extern void obj_model8_zoom_oam_180_c85c(void);
extern void obj_model8_zoom_oam_190_c664(void);
extern void obj_model8_zoom_vel7_oam_130_aaa0(void);
extern void obj_model8_zoom_vel7_oam_130_acd8(void);
extern void obj_model8_zoom_vel9_b2d8(void);
extern void obj_model8_zoom_vel9_b4f0(void);
extern void obj_model8_zoom_vel9_b708(void);
extern void obj_model8_zoom_xslide_a770(void);
extern void obj_perm_spin8_e08c(void);
extern void obj_point_fixed_ca54(void);
extern void obj_point_grow_814c(void);
extern void obj_point_shrink_cb70(void);
extern void obj_point_slide_x_oam_160_cd9c(void);
extern void obj_point_slide_x_oam_a0_cc8c(void);
extern void obj_point_static_oam_160_a99c(void);
extern void obj_rise_oam_fb70(void);
extern void obj_rotx_zoom12_f0c0(void);
extern void obj_sink_oam_fa68(void);
extern void obj_sized_point_d494(void);
extern void obj_spin_model4_d990(void);
extern void obj_tilt_model5_d5a0(void);
extern void obj_tilt_model5_d798(void);
extern void obj_tilt_zoom2_b920(void);
extern void obj_tilt_zoom2_bcd4(void);
extern void obj_tilt_zoom2_bea8(void);
extern void obj_tilt_zoom2_oam_c0_baf4(void);
extern void obj_turn_zoom12_ee84(void);
extern void obj_zoom_fixed10_accel_9304(void);
extern void obj_zoom_fixed5_size100_8254(void);
extern void obj_zoom_fixed6_accel_910c(void);
extern void obj_zoom_model8_dbf0(void);
extern void obj_zoom_spin5_size200_84cc(void);
extern void obj_zoom_spin6_shrink_8754(void);
extern void obj_zoom_spin6_shrink_89c0(void);
extern void obj_zoom_spin6_shrink_8c30(void);
extern void obj_zoom_spin6_shrink_8ea0(void);
extern void obj_zoom_tilt4_f6dc(void);
extern void spin_offset_9ea4(void);
extern void spin_offset_a0cc(void);
extern void spin_scroll_9a7c(void);
extern void spin_scroll_9c94(void);
extern void zoom_bounce_94fc(void);
extern void zoom_bounce_97bc(void);
extern void zoom_turn_a2f8(void);
extern void zoom_turn_a534(void);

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

struct ObjRecord
{
    u8 filler0[4];
    u16 unk4;
    u16 unk6;
    u8 filler8[4];
    u16 unkC;
    u8 filler10[0x34 - 0x10];
    u32 model;
};

struct Point1Obj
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

struct Point1Local
{
    s32 x;
    s32 y;
    s32 z;
    u32 model;
};

struct ModelCtx
{
    u8 filler0[0x38];
    u32 model;
};

extern struct ModelCtx *gModelCtx;

u32 block_flag_byte(struct ObjRecord *rec);
void oam_list_rows_b(u32 model, u32 h);
void offset_words_camera(s32 *x, s32 *y, s32 *z, u32 w);
void oam_place_points(u32 *slot, u32 h, s32 x, s32 y, s32 z, u32 a, u32 b);

// Spawns the fall-accel point effect obj_fall_accel_fc78 (1 point, attr 0x4184, start data
// gPointModelStartFallAccelFc78, 2 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_65f8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xC, obj_fall_accel_fc78, 0x4184, 0, 0, 1, flag,
                 flag, gPointModelStartFallAccelFc78, 2);
}

// Spawns the rising OAM effect (obj_rise_oam_fb70, 1 point, start data gUnk_085065F4, 1 entry) at x, y, z.
// flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_65f4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x41, obj_rise_oam_fb70, 0x40DC, 0, 0, 1, flag,
                 flag, gUnk_085065F4, 1);
}

/* Spawns obj_sink_oam_fa68 at (x, y, z) with one start entry from gPointModelStartSinkOamFa68.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_65f0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 9, obj_sink_oam_fa68, 0x4182, 0, 0, 1, flag,
                 flag, gPointModelStartSinkOamFa68, 1);
}

// Spawns the glide-x point effect at (x, y, z), with one point that starts from the
// gPointModelStartGlideXF958 table; flag is passed as both flag arguments.
void spawn_tbl_65e8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x79, obj_glide_x_f958, 0x400C, 5, 0, 1, flag,
                 flag, gPointModelStartGlideXF958, 2);
}

// Spawns the zoom-tilt point model at (x, y, z) with the start data in gPointModelStartZoomTilt4F6dc.
// flags goes to both flag arguments of fx_obj_spawn.
void spawn_tbl_65dc(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_tilt4_f6dc, 0x415C, 5, 0, 4, flags,
                 0, gPointModelStartZoomTilt4F6dc, 3);
}

/* Spawns the accelerating tilt effect obj_accel_tilt5_f4e4 (5 points, start table gPointModelStartAccelTilt5F4e4 with 6 entries) at (x, y, z). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_65c4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_accel_tilt5_f4e4, 0x4165, 0, 0, 5, flag,
                 flag, gPointModelStartAccelTilt5F4e4, 6);
}

/* Spawns the drifting point effect (obj_drift_point_f3c4, start table gPointModelStartDriftPointF3c4)
 * at (x, y, z). This spawn takes no flags, so flag is unused. */
void spawn_tbl_65b4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_f3c4, 0x4159, 5, 0, 1, 0,
                 0, gPointModelStartDriftPointF3c4, 4);
}

// Spawns the drift-point effect at (x, y, z): one point, with the gPointModelStartDriftPointF2a4
// table (4 entries). The flag argument is unused.
void spawn_tbl_65a4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_f2a4, 0x4159, 5, 0, 1, 0,
                 0, gPointModelStartDriftPointF2a4, 4);
}

// Spawns the rotate-x zoom effect obj_rotx_zoom12_f0c0 at x, y, z for 12 points, using the point-model start data in gPointModelStartRotxZoom12F0c0 (2 words). flag goes to the first flag argument of fx_obj_spawn; the second is 0.
void spawn_tbl_659c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_rotx_zoom12_f0c0, 0x415B, 0, 0, 0xC, flag,
                 0, gPointModelStartRotxZoom12F0c0, 2);
}

// Spawns the turn-and-zoom point model (obj_turn_zoom12_ee84) at (x, y, z).
// flag sets the object's bit 7; its bit 6 is cleared.
void spawn_tbl_6594(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_turn_zoom12_ee84, 0x415B, 1, 0, 0xC, flag,
                 0, gPointModelStartTurnZoom12Ee84, 2);
}

// Spawns the angle-zoom point effect obj_angle_zoom8_ec14 (8 points, attr 0x415B, start data
// gPointModelStartAngleZoom8Ec14, 3 entries) at x, y, z. flag goes to the first of fx_obj_spawn's flag
// arguments; the second is always 0.
void spawn_tbl_6588(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_angle_zoom8_ec14, 0x415B, 0, 0, 8, flag,
                 0, gPointModelStartAngleZoom8Ec14, 3);
}

// Spawns the angle-zoom effect (obj_angle_zoom4_e998, 4 points, start data gPointModelStartAngleZoom4E998, 3 entries)
// at x, y, z. flag is passed as the first flag argument only.
void spawn_tbl_657c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_angle_zoom4_e998, 0x4159, 0, 0, 4, flag,
                 0, gPointModelStartAngleZoom4E998, 3);
}

/* Spawns obj_angle_zoom4_e71c at (x, y, z) with three start entries from gPointModelStartAngleZoom4E71c.
 * flag goes to the first flag argument of fx_obj_spawn; the second is 0. */
void spawn_tbl_6570(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_angle_zoom4_e71c, 0x415B, 0, 0, 4, flag,
                 0, gPointModelStartAngleZoom4E71c, 3);
}

/* Spawns the accelerating tilt effect obj_accel_tilt9_e4f0 (9 points, start table gPointModelStartAccelTilt9E4f0 with 6 entries) at (x, y, z). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6558(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_accel_tilt9_e4f0, 0x417D, 0, 0, 9, flag,
                 flag, gPointModelStartAccelTilt9E4f0, 6);
}

// Spawns the accelerating tilt effect (obj_accel_tilt9_e2c4, 9 points, start data gPointModelStartAccelTilt9E2c4,
// 6 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6540(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_accel_tilt9_e2c4, 0x417C, 0, 0, 9, flag,
                 flag, gPointModelStartAccelTilt9E2c4, 6);
}

// Spawns the permanent spin point effect obj_perm_spin8_e08c (8 points, attr 0x4175, start data
// gPermSpin8DataE08c, 3 entries) at x, y, z. flag goes to the second of fx_obj_spawn's flag arguments;
// the first is always 0.
void spawn_tbl_6534(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x15, obj_perm_spin8_e08c, 0x4175, 0, 0, 8, 0,
                 flag, gPermSpin8DataE08c, 3);
}

/* Spawns a fixed point effect (obj_fixed_point_df7c) at the given position. */
void spawn_cb_df7d(u32 posX, u32 posY, u32 posZ, u32 flag)
{
    fx_obj_spawn(posX, posY, posZ, 0, obj_fixed_point_df7c, 0x415B, 5, 0, 1, flag,
                 0, 0, 0);
}

// Spawns the fixed point effect obj_fixed_point_de6c (1 point, attr 0x4159, mode 5, no start data) at x, y, z.
// flag goes to the first flag argument of fx_obj_spawn; the second is 0.
void spawn_cb_de6d(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_fixed_point_de6c, 0x4159, 5, 0, 1, flag,
                 0, 0, 0);
}

/* Spawns a zoom-model8 point object at (x, y, z) that runs obj_zoom_model8_dbf0. The angle
   table is filled only when flag is 0. */
void spawn_tbl_6528(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_zoom_model8_dbf0, 0x415B, 1, 0, 8, flag,
                 0, gZoomModel8DataDbf0, 3);
}

/* Spawns the spinning model effect obj_spin_model4_d990 (4 points, start table gSpinModel4DataD990 with 4 entries) at (x, y, z). flag is passed as fx_obj_spawn's second flag argument; the first is 0. */
void spawn_tbl_6518(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x17, obj_spin_model4_d990, 0x4175, 0, 0, 4, 0,
                 flag, gSpinModel4DataD990, 4);
}

// Spawns the five-point grow-and-fall effect (obj_tilt_model5_d798, start table
// gTiltModel5DataD798) at (x, y, z); flag is passed as both flag arguments.
void spawn_tbl_6500(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_tilt_model5_d798, 0x4172, 3, 0, 5, flag,
                 flag, gTiltModel5DataD798, 6);
}

// Spawns a tilt-model-5 point object at (x, y, z). The start data gTiltModel5DataD5a0
// (6 words) seeds the per-object state, and flag goes to both flag arguments of fx_obj_spawn.
void spawn_tbl_64e8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_tilt_model5_d5a0, 0x4172, 3, 0, 5, flag,
                 flag, gTiltModel5DataD5a0, 6);
}

/* Spawns obj_sized_point_d494 at (x, y, z) with the single start entry in gSizedPointDataD494.
 * flag goes to the first flag argument of fx_obj_spawn; the second is 0. */
void spawn_tbl_64e4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_sized_point_d494, 0x4159, 4, 0, 1, flag,
                 0, gSizedPointDataD494, 1);
}

// Spawns the drifting point effect obj_drift_x_point_d37c (1 point, attr 0x415B, start data
// gDriftXPointDataD37c, 2 entries) at x, y, z. flag goes to the first of fx_obj_spawn's flag arguments;
// the second is always 0.
void spawn_tbl_64dc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_x_point_d37c, 0x415B, 0, 0, 1, flag,
                 0, gDriftXPointDataD37c, 2);
}

// Spawns the drifting point effect (obj_drift_point_d248, 1 point, drift data gDriftPointDataD248, 4 entries)
// at x, y, z. flag is passed as the first flag argument only.
void spawn_tbl_64cc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_d248, 0x4159, 0, 0, 1, flag,
                 0, gDriftPointDataD248, 4);
}

// Spawns the drifting point effect obj_drift_point_d114 (1 point, attr 0x4159, drift data gDriftPointDataD114,
// 4 words: offset and velocity for X and Y) at x, y, z. flag goes to the first of fx_obj_spawn's flag arguments;
// the second is always 0.
void spawn_tbl_64bc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_d114, 0x4159, 0, 0, 1, flag,
                 0, gDriftPointDataD114, 4);
}

/* Spawns the drifting point effect obj_drift_point_cfe0 (1 point, start table gDriftPointDataCfe0 with 4 entries) at (x, y, z). flag is passed as fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_64ac(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_cfe0, 0x415B, 0, 0, 1, flag,
                 0, gDriftPointDataCfe0, 4);
}

// Spawns the drifting point effect obj_drift_point_ceac (1 point, attr 0x415B, start data
// gDriftPointDataCeac, 4 entries) at x, y, z. flag goes to the first of fx_obj_spawn's flag arguments;
// the second is always 0.
void spawn_tbl_649c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_drift_point_ceac, 0x415B, 0, 0, 1, flag,
                 0, gDriftPointDataCeac, 4);
}

/* Spawns obj_point_slide_x_oam_160_cd9c at (x, y, z) with the single start entry in gUnk_08506498.
 * flag goes to the first flag argument of fx_obj_spawn; the second is 0. */
void spawn_tbl_6498(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_slide_x_oam_160_cd9c, 0x4159, 1, 0, 1, flag,
                 0, gUnk_08506498, 1);
}

/* Spawns the sliding point effect obj_point_slide_x_oam_a0_cc8c (mode 1, 1 point, start table gUnk_08506494 with 1 entry) at (x, y, z). flag is passed as fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_6494(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_slide_x_oam_a0_cc8c, 0x4159, 1, 0, 1, flag,
                 0, gUnk_08506494, 1);
}

// Spawns the point-shrink effect obj_point_shrink_cb70 (1 point, attr 0x416B, start data
// gPointShrinkDataCb70, 1 entry) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6490(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xC, obj_point_shrink_cb70, 0x416B, 0, 0, 1, flag,
                 flag, gPointShrinkDataCb70, 1);
}

/* Spawns the fixed point effect (type 3, attr 0x416A) at x, y, z with callback obj_point_fixed_ca54; flag is
 * passed as both of the spawn's flag arguments. */
void spawn_cb_ca55(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 3, obj_point_fixed_ca54, 0x416A, 0, 0, 1, flag,
                 flag, 0, 0);
}

// Spawns the model-8 zoom effect at (x, y, z), with 8 points that start from the
// gZoomModel8Oam180DataC85c table (2 entries). flag is the first of the two flag arguments.
void spawn_tbl_6488(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_oam_180_c85c, 0x4159, 1, 0, 8, flag,
                 0, gZoomModel8Oam180DataC85c, 2);
}

// Spawns the 8-model zoom point (obj_model8_zoom_oam_190_c664) at (x, y, z) with the start data in
// gZoomModel8Oam190DataC664. flags goes to both flag arguments of fx_obj_spawn.
void spawn_tbl_6480(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_oam_190_c664, 0x4159, 1, 0, 8, flags,
                 0, gZoomModel8Oam190DataC664, 2);
}

// Spawns the model-8 zoom effect at (x, y, z), with 8 points that start from the
// gZoomModel8DataC46c table (2 entries). flag is the first of the two flag arguments.
void spawn_tbl_6478(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_c46c, 0x4159, 1, 0, 8, flag,
                 0, gZoomModel8DataC46c, 2);
}

// Spawns the 8-model zoom point (obj_model8_zoom_c274) at (x, y, z) with the start data in
// gZoomModel8DataC274. flags goes to both flag arguments of fx_obj_spawn.
void spawn_tbl_6470(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_c274, 0x415A, 1, 0, 8, flags,
                 0, gZoomModel8DataC274, 2);
}

// Spawns the 8-model zoom point (obj_model8_zoom_c07c) at (x, y, z) with the start data in
// gZoomModel8DataC07c. flag goes to both flag arguments of fx_obj_spawn.
void spawn_tbl_6468(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_c07c, 0x4159, 1, 0, 8, flag,
                 0, gZoomModel8DataC07c, 2);
}

// Spawns the tilt-zoom point effect obj_tilt_zoom2_bea8 (2 points, attr 0x4159, start data
// gZoomTilt2DataBea8, 2 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_tbl_6460(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom2_bea8, 0x4159, 0, 0, 2, flag,
                 flag, gZoomTilt2DataBea8, 2);
}

/* Spawns obj_tilt_zoom2_bcd4 at (x, y, z) with the two start entries in gZoomTilt2DataBcd4.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6458(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom2_bcd4, 0x4159, 0, 0, 2, flag,
                 flag, gZoomTilt2DataBcd4, 2);
}

/* Spawns the tilting zoom effect obj_tilt_zoom2_oam_c0_baf4 (2 points, start table gZoomTilt2OamC0DataBaf4 with 2 entries) at (x, y, z). flag is passed as fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_6450(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom2_oam_c0_baf4, 0x4159, 0, 0, 2, flag,
                 0, gZoomTilt2OamC0DataBaf4, 2);
}

// Spawns the tilt-zoom point effect obj_tilt_zoom2_b920 (2 points, attr 0x4159, start data
// gZoomTilt2DataB920, 2 entries) at x, y, z. flag goes to the first of fx_obj_spawn's flag arguments;
// the second is always 0.
void spawn_tbl_6448(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_tilt_zoom2_b920, 0x4159, 0, 0, 2, flag,
                 0, gZoomTilt2DataB920, 2);
}

/* Spawns obj_model8_zoom_vel9_b708 at (x, y, z) with the two start entries in gZoomModel8Vel9DataB708.
 * flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6440(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x15, obj_model8_zoom_vel9_b708, 0x4175, 0, 0, 8, flag,
                 flag, gZoomModel8Vel9DataB708, 2);
}

/* Spawns the zoom-velocity model effect obj_model8_zoom_vel9_b4f0 (type 0x13, 8 points, start data
 * gZoomModel8Vel9DataB4f0, 2 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6438(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_model8_zoom_vel9_b4f0, 0x4175, 0, 0, 8, flag,
                 flag, gZoomModel8Vel9DataB4f0, 2);
}

/* Spawns the zoom effect obj_model8_zoom_vel9_b2d8 (8 points, start table gZoomModel8Vel9DataB2d8 with 2 entries) at (x, y, z). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6430(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x11, obj_model8_zoom_vel9_b2d8, 0x4175, 0, 0, 8, flag,
                 flag, gZoomModel8Vel9DataB2d8, 2);
}

/* Spawns the model-5 zoom-fall effect at (x, y, z): five points that start from gZoomFallModel5DataB0e0. */
void spawn_tbl_6418(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_model5_zoom_fall_oam_b0e0, 0x4172, 3, 0, 5, flag,
                 flag, gZoomFallModel5DataB0e0, 6);
}

/* Spawns the model-5 zoom-drop effect obj_model5_zoom_drop_af10 at (x, y, z): five points that start from gStartDataObjModel5ZoomDropAf10 (4 entries). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_tbl_6408(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, obj_model5_zoom_drop_af10, 0x4175, 0, 0, 5, flag,
                 flag, gStartDataObjModel5ZoomDropAf10, 4);
}

/* Spawns obj_model8_zoom_vel7_oam_130_acd8 at (x, y, z) with the three start entries in
 * gStartDataObjModel8ZoomVel7Oam130Acd8. flag goes to the first flag argument of fx_obj_spawn; the second is 0. */
void spawn_tbl_63fc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_vel7_oam_130_acd8, 0x415B, 0, 0, 8, flag,
                 0, gStartDataObjModel8ZoomVel7Oam130Acd8, 3);
}

// Spawns the 8-model zoom point (obj_model8_zoom_vel7_oam_130_aaa0) at (x, y, z) with the start data in
// gStartDataObjModel8ZoomVel7Oam130Aaa0. flags goes to both flag arguments of fx_obj_spawn.
void spawn_tbl_63f0(u32 x, u32 y, u32 z, u32 flags)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_vel7_oam_130_aaa0, 0x415B, 4, 0, 8, flags,
                 0, gStartDataObjModel8ZoomVel7Oam130Aaa0, 3);
}

/* Spawns one static-OAM point object (obj_point_static_oam_160_a99c, one point, no start data) at
 * (x, y, z). flag is passed as fx_obj_spawn's first flag argument; the second is 0. */
void spawn_cb_a99d(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_point_static_oam_160_a99c, 0x415B, 5, 0, 1, flag,
                 0, 0, 0);
}

/* Spawns the zoom-and-slide effect obj_model8_zoom_xslide_a770 (8 points, start table gStartDataObjModel8ZoomXslideA770 with 3 entries) at (x, y, z). flag is passed as fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_63e4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, obj_model8_zoom_xslide_a770, 0x4159, 0, 0, 8, flag,
                 0, gStartDataObjModel8ZoomXslideA770, 3);
}

/* Spawns zoom_turn_a534 at (x, y, z) with the three start entries in gStartDataZoomTurnA534.
 * flag goes to the first flag argument of fx_obj_spawn; the second is 0. */
void spawn_tbl_63d8(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, zoom_turn_a534, 0x4159, 0, 0, 8, flag,
                 0, gStartDataZoomTurnA534, 3);
}

/* Spawns the zoom-turn effect zoom_turn_a2f8 (type 0, 8 points, start data gStartDataZoomTurnA2f8,
 * 3 entries) at x, y, z. flag goes to fx_obj_spawn's first flag argument; the second is 0. */
void spawn_tbl_63cc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, zoom_turn_a2f8, 0x4159, 0, 0, 8, flag,
                 0, gStartDataZoomTurnA2f8, 3);
}

/* Spawns the spinning offset effect spin_offset_a0cc (4 points, start table gStartDataSpinOffsetA0cc with 3 entries) at (x, y, z). flag is passed as fx_obj_spawn's second flag argument; the first is 0. */
void spawn_tbl_63c0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xF, spin_offset_a0cc, 0x4174, 0, 0, 4, 0,
                 flag, gStartDataSpinOffsetA0cc, 3);
}

/* Spawns the spinning-offset point effect spin_offset_9ea4 at x, y, z (type 0xF, 4 points, start data
 * gStartDataSpinOffset9ea4, 3 entries). flag goes to fx_obj_spawn's second flag argument; the first is 0. */
void spawn_tbl_63b4(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xF, spin_offset_9ea4, 0x4174, 0, 0, 4, 0,
                 flag, gStartDataSpinOffset9ea4, 3);
}

// Spawns the spin-scroll point effect spin_scroll_9c94 (4 points, attr 0x4174, start data
// gStartDataSpinScroll9c94, 2 entries) at x, y, z. flag goes to fx_obj_spawn's second flag argument;
// the first is 0.
void spawn_tbl_63ac(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x13, spin_scroll_9c94, 0x4174, 0, 0, 4, 0,
                 flag, gStartDataSpinScroll9c94, 2);
}

/* Spawns the spin-scroll effect spin_scroll_9a7c (type 0xF, 4 points, start data gStartDataSpinScroll9a7c,
 * 2 entries) at x, y, z. flag goes to fx_obj_spawn's second flag argument; the first is 0. */
void spawn_spin_scroll_9a7c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0xF, spin_scroll_9a7c, 0x4174, 0, 0, 4, 0,
                 flag, gStartDataSpinScroll9a7c, 2);
}

// Spawns the zoom-bounce effect zoom_bounce_97bc (type 0, mode 4, 4 points, start data
// gStartDataZoomBounce97bc, 7 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_zoom_bounce_97bc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, zoom_bounce_97bc, 0x4173, 4, 0, 4, flag,
                 flag, gStartDataZoomBounce97bc, 7);
}

/* Spawns the zoom-bounce effect zoom_bounce_94fc (type 0, mode 4, 4 points, start data
 * gStartDataZoomBounce94fc, 7 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_zoom_bounce_94fc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0, zoom_bounce_94fc, 0x4173, 4, 0, 4, flag,
                 flag, gStartDataZoomBounce94fc, 7);
}

/* Spawns the zoom effect obj_zoom_fixed10_accel_9304 at x, y, z (type 0x1A, 10 points, start data
 * gStartDataObjZoomFixed10Accel9304, 5 entries). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_fixed10_accel_9304(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_zoom_fixed10_accel_9304, 0x4172, 0, 0, 0xA, flag,
                 flag, gStartDataObjZoomFixed10Accel9304, 5);
}

/* Spawns the fixed-zoom accelerating effect obj_zoom_fixed6_accel_910c (type 0x10, 6 points, start data
 * gStartDataObjZoomFixed6Accel910c, 6 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_fixed6_accel_910c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x10, obj_zoom_fixed6_accel_910c, 0x4172, 0, 0, 6, flag,
                 flag, gStartDataObjZoomFixed6Accel910c, 6);
}

/* Spawns the zoom-spin-shrink effect obj_zoom_spin6_shrink_8ea0 at x, y, z (type 0x25, 6 points, start data
 * gStartDataObjZoomSpin6Shrink8ea0, 5 entries). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_spin6_shrink_8ea0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x25, obj_zoom_spin6_shrink_8ea0, 0x4165, 0, 0, 6, flag,
                 flag, gStartDataObjZoomSpin6Shrink8ea0, 5);
}

// Spawns the zoom-spin-shrink effect obj_zoom_spin6_shrink_8c30 (6 points, start data
// gStartDataObjZoomSpin6Shrink8c30, 5 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_obj_zoom_spin6_shrink_8c30(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1B, obj_zoom_spin6_shrink_8c30, 0x4165, 0, 0, 6, flag,
                 flag, gStartDataObjZoomSpin6Shrink8c30, 5);
}

/* Spawns the zoom-spin-shrink effect obj_zoom_spin6_shrink_89c0 at x, y, z (type 0x1B, 6 points, start data
 * gStartDataObjZoomSpin6Shrink89c0, 5 entries). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_spin6_shrink_89c0(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1B, obj_zoom_spin6_shrink_89c0, 0x4165, 0, 0, 6, flag,
                 flag, gStartDataObjZoomSpin6Shrink89c0, 5);
}

// Spawns the zoom-and-spin effect obj_zoom_spin6_shrink_8754 (6 points, attr 0x4165, start data
// gStartDataObjZoomSpin6Shrink8754, 5 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_obj_zoom_spin6_shrink_8754(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1B, obj_zoom_spin6_shrink_8754, 0x4165, 0, 0, 6, flag,
                 flag, gStartDataObjZoomSpin6Shrink8754, 5);
}

/* Spawns the zoom-spin effect obj_zoom_spin5_size200_84cc (type 0x22, 5 points, start data
 * gStartDataObjZoomSpin5Size20084cc, 5 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_zoom_spin5_size200_84cc(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x22, obj_zoom_spin5_size200_84cc, 0x4165, 0, 0, 5, flag,
                 flag, gStartDataObjZoomSpin5Size20084cc, 5);
}

// Spawns the zoom burst obj_zoom_fixed5_size100_8254 (type 0x1A, 5 points, start data
// gStartDataObjZoomFixed5Size1008254, 4 entries) at x, y, z. flag goes to both of fx_obj_spawn's flag arguments.
void spawn_obj_zoom_fixed5_size100_8254(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 0x1A, obj_zoom_fixed5_size100_8254, 0x4164, 0, 0, 5, flag,
                 flag, gStartDataObjZoomFixed5Size1008254, 4);
}

/* Spawns the point-grow effect obj_point_grow_814c (one point, attr 0x4169, one start entry from gUnk_085062C8) at (x, y, z). flag goes to both of fx_obj_spawn's flag arguments. */
void spawn_obj_point_grow_814c(u32 x, u32 y, u32 z, u32 flag)
{
    fx_obj_spawn(x, y, z, 5, obj_point_grow_814c, 0x4169, 0, 0, 1, flag,
                 flag, gUnk_085062C8, 1);
}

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
    rowCount = block_flag_byte(rec);
    modelSaved = 0;
    oam_list_rows_b(pt.model, rowCount);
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
    scale -= step;
    step = (step * 31) / 32;
    rec->unk4 = scale;
    rec->unk6 = scale;
    state = obj->data;
    *state++ = scale;
    *state = step;
}
