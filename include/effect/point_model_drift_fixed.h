#ifndef GUARD_EFFECT_POINT_MODEL_DRIFT_FIXED_H
#define GUARD_EFFECT_POINT_MODEL_DRIFT_FIXED_H

#include "global.h"

struct Point1Obj;

/* Single points and models that drift at a constant speed, fall or spin. */

void obj_drift_point_ceac(struct Point1Obj *obj);
void obj_drift_point_cfe0(struct Point1Obj *obj);
void obj_drift_point_d114(struct Point1Obj *obj);
void obj_drift_point_d248(struct Point1Obj *obj);
void obj_drift_x_point_d37c(struct Point1Obj *obj);
void obj_sized_point_d494(struct Point1Obj *obj);
void obj_tilt_model5_d5a0(struct Point1Obj *obj);
void obj_tilt_model5_d798(struct Point1Obj *obj);
void obj_spin_model4_d990(struct Point1Obj *obj);
void obj_zoom_model8_dbf0(struct Point1Obj *obj);
void obj_fixed_point_de6c(struct Point1Obj *obj);
void obj_fixed_point_df7c(struct Point1Obj *obj);
void obj_perm_spin8_e08c(struct Point1Obj *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_DRIFT_FIXED_H */
