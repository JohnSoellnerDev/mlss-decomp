#ifndef GUARD_EFFECT_POINT_MODEL_DRIFT_GROW_H
#define GUARD_EFFECT_POINT_MODEL_DRIFT_GROW_H

#include "global.h"

struct Point1Obj;
struct PointObj;

/* Drifting and growing points, and zoom bursts that spin. */

void obj_drift_shrink_9050(struct PointObj *obj);
void obj_drift_point_9190(struct Point1Obj *obj);
void obj_zoom_tilt_model2_92b4(struct Point1Obj *obj);
void obj_zoom_tilt_model2_948c(struct Point1Obj *obj);
void obj_drift_grow_9664(struct Point1Obj *obj);
void obj_drift_spin_late_shrink_97a4(struct Point1Obj *obj);
void obj_grow_spin_shrink_9924(struct Point1Obj *obj);
void obj_zoom_spin6_9a84(struct Point1Obj *obj);
void obj_zoom_spin6_9cc8(struct Point1Obj *obj);
void obj_spin_zoom5_9f20(struct Point1Obj *obj);
void obj_grow_spin_point_a1d4(struct Point1Obj *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_DRIFT_GROW_H */
