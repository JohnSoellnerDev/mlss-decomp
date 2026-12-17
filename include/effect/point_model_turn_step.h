#ifndef GUARD_EFFECT_POINT_MODEL_TURN_STEP_H
#define GUARD_EFFECT_POINT_MODEL_TURN_STEP_H

#include "global.h"

struct Point1Obj;

/* Spinning four-piece models and stepped-zoom single points. */

void obj_spin_model4_minus3(struct Point1Obj *obj);
void obj_spin_model4_plus3(struct Point1Obj *obj);
void obj_point1_zoom_step31(struct Point1Obj *obj);
void obj_point1_zoom_step15(struct Point1Obj *obj);
void obj_zoom_model8_turn_rem6(struct Point1Obj *obj);
void obj_zoom_model8_2aa8(struct Point1Obj *obj);
void obj_pulse_tilt_turn4(struct Point1Obj *obj);
void obj_point1_decay31_2f58(struct Point1Obj *obj);
void obj_point1_decay31_3064(struct Point1Obj *obj);
void obj_point1_zoom_step_half_3170(struct Point1Obj *obj);
void obj_point1_zoom_step35_32b8(struct Point1Obj *obj);
void obj_point1_rem140_3404(struct Point1Obj *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_TURN_STEP_H */
