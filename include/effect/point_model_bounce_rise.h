#ifndef GUARD_EFFECT_POINT_MODEL_BOUNCE_RISE_H
#define GUARD_EFFECT_POINT_MODEL_BOUNCE_RISE_H

#include "global.h"

struct Point1Obj;
struct PointObj;

/* Bouncing zoom points and spinning models that rise. */

void obj_bounce_zoom_point_a(struct PointObj *obj);
void obj_bounce_zoom_point_b(struct PointObj *obj);
void obj_bounce_zoom_model10(struct PointObj *obj);
void obj_bounce_point_plain(struct Point1Obj *obj);
void obj_spin_rise_model3_fast(struct Point1Obj *obj);
void obj_spin_rise_model3_a(struct Point1Obj *obj);
void obj_spin_rise_model3_b(struct Point1Obj *obj);
void obj_spin_rise_model3_c(struct Point1Obj *obj);
void obj_spin_rise_model12(struct Point1Obj *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_BOUNCE_RISE_H */
