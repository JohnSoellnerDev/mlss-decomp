#ifndef GUARD_EFFECT_POINT_MODEL_BOUNCE_RISE_H
#define GUARD_EFFECT_POINT_MODEL_BOUNCE_RISE_H

#include "global.h"

struct PointModel;

/* Bouncing zoom points and spinning models that rise. */

void obj_bounce_zoom_point_a(struct PointModel *obj);
void obj_bounce_zoom_point_b(struct PointModel *obj);
void obj_bounce_zoom_model10(struct PointModel *obj);
void obj_bounce_point_plain(struct PointModel *obj);
void obj_spin_rise_model3_fast(struct PointModel *obj);
void obj_spin_rise_model3_a(struct PointModel *obj);
void obj_spin_rise_model3_b(struct PointModel *obj);
void obj_spin_rise_model3_c(struct PointModel *obj);
void obj_spin_rise_model12(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_BOUNCE_RISE_H */
