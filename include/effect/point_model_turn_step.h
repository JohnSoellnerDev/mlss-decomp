#ifndef GUARD_EFFECT_POINT_MODEL_TURN_STEP_H
#define GUARD_EFFECT_POINT_MODEL_TURN_STEP_H

#include "global.h"

struct PointModel;

/* Spinning four-piece models and stepped-zoom single points. */

void obj_spin_model4_minus3(struct PointModel *obj);
void obj_spin_model4_plus3(struct PointModel *obj);
void obj_point1_zoom_step31(struct PointModel *obj);
void obj_point1_zoom_step15(struct PointModel *obj);
void obj_zoom_model8_turn_rem6(struct PointModel *obj);
void obj_zoom_model8_2aa8(struct PointModel *obj);
void obj_pulse_tilt_turn4(struct PointModel *obj);
void obj_point1_decay31_2f58(struct PointModel *obj);
void obj_point1_decay31_3064(struct PointModel *obj);
void obj_point1_zoom_step_half_3170(struct PointModel *obj);
void obj_point1_zoom_step35_32b8(struct PointModel *obj);
void obj_point1_rem140_3404(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_TURN_STEP_H */
