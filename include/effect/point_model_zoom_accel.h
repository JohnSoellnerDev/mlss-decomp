#ifndef GUARD_EFFECT_POINT_MODEL_ZOOM_ACCEL_H
#define GUARD_EFFECT_POINT_MODEL_ZOOM_ACCEL_H

#include "global.h"

struct PointModel;

/* Fixed-point zoom bursts that accelerate, grow and fall. */

void obj_zoom_fixed5_size100_8254(struct PointModel *obj);
void obj_zoom_spin5_size200_84cc(struct PointModel *obj);
void obj_zoom_spin6_shrink_8754(struct PointModel *obj);
void obj_zoom_spin6_shrink_89c0(struct PointModel *obj);
void obj_zoom_spin6_shrink_8c30(struct PointModel *obj);
void obj_zoom_spin6_shrink_8ea0(struct PointModel *obj);
void obj_zoom_fixed6_accel_910c(struct PointModel *obj);
void obj_zoom_fixed10_accel_9304(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_ZOOM_ACCEL_H */
