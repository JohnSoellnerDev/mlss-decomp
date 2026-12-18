#ifndef GUARD_EFFECT_POINT_MODEL_GLIDE_SINK_H
#define GUARD_EFFECT_POINT_MODEL_GLIDE_SINK_H

#include "global.h"

struct PointObj;
struct Point1Obj;

/* Gliding, sinking and falling-accelerating points, with spinning zoom bursts. */

void obj_zoom_tilt4_f6dc(struct Point1Obj *obj);
void obj_glide_x_f958(struct Point1Obj *obj);
void obj_sink_oam_fa68(struct Point1Obj *obj);
void obj_rise_oam_fb70(struct Point1Obj *obj);
void obj_fall_accel_fc78(struct Point1Obj *obj);
void obj_fall_accel_fd84(struct PointObj *obj);
void obj_rec_x_drift_fe90(struct PointObj *obj);
void obj_fall_accel_ffc0(struct PointObj *obj);
void obj_fall_accel_00cc(struct PointObj *obj);
void obj_rec_x_drift_01d8(struct PointObj *obj);
void obj_zoom_spin8_0308(struct PointObj *obj);
void obj_zoom_spin8_0578(struct PointObj *obj);
void obj_zoom_spin8_07fc(struct PointObj *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_GLIDE_SINK_H */
