#ifndef GUARD_EFFECT_POINT_MODEL_HEIGHT_TURN_H
#define GUARD_EFFECT_POINT_MODEL_HEIGHT_TURN_H

#include "global.h"

struct Point1Obj;

/* Points that change height, fall or drift, and turning zoom bursts. */

void obj_pulse_zoom_point(struct Point1Obj *obj);
void obj_grow_zoom_point(struct Point1Obj *obj);
void obj_turn_zoom4_5830(struct Point1Obj *obj);
void obj_drift_y_60c0(struct Point1Obj *obj);
void obj_drift_y_3060(struct Point1Obj *obj);
void obj_drift_y_1830(struct Point1Obj *obj);
void obj_fall_y_60c0(struct Point1Obj *obj);
void obj_fall_y_3060(struct Point1Obj *obj);
void obj_fall_y_1830(struct Point1Obj *obj);
void obj_tilt_zoom8_6128(struct Point1Obj *obj);
void obj_turn_zoom4_6310(struct Point1Obj *obj);
void obj_tilt_zoom8_6560(struct Point1Obj *obj);
void obj_turn_zoom4_6748(struct Point1Obj *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_HEIGHT_TURN_H */
