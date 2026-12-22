#ifndef GUARD_EFFECT_POINT_MODEL_HEIGHT_TURN_H
#define GUARD_EFFECT_POINT_MODEL_HEIGHT_TURN_H

#include "global.h"

struct PointModel;

/* Points that change height, fall or drift, and turning zoom bursts. */

void obj_pulse_zoom_point(struct PointModel *obj);
void obj_grow_zoom_point(struct PointModel *obj);
void obj_turn_zoom4_5830(struct PointModel *obj);
void obj_drift_y_60c0(struct PointModel *obj);
void obj_drift_y_3060(struct PointModel *obj);
void obj_drift_y_1830(struct PointModel *obj);
void obj_fall_y_60c0(struct PointModel *obj);
void obj_fall_y_3060(struct PointModel *obj);
void obj_fall_y_1830(struct PointModel *obj);
void obj_tilt_zoom8_6128(struct PointModel *obj);
void obj_turn_zoom4_6310(struct PointModel *obj);
void obj_tilt_zoom8_6560(struct PointModel *obj);
void obj_turn_zoom4_6748(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_HEIGHT_TURN_H */
