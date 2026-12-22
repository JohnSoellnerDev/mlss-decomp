#ifndef GUARD_EFFECT_POINT_MODEL_ACCEL_TILT_H
#define GUARD_EFFECT_POINT_MODEL_ACCEL_TILT_H

#include "global.h"

struct PointModel;

/* Accelerating zoom bursts and zoom models turned by the object's angle. */

void obj_accel_tilt9_e2c4(struct PointModel *obj);
void obj_accel_tilt9_e4f0(struct PointModel *obj);
void obj_angle_zoom4_e71c(struct PointModel *obj);
void obj_angle_zoom4_e998(struct PointModel *obj);
void obj_angle_zoom8_ec14(struct PointModel *obj);
void obj_turn_zoom12_ee84(struct PointModel *obj);
void obj_rotx_zoom12_f0c0(struct PointModel *obj);
void obj_drift_point_f2a4(struct PointModel *obj);
void obj_drift_point_f3c4(struct PointModel *obj);
void obj_accel_tilt5_f4e4(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_ACCEL_TILT_H */
