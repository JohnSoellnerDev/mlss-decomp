#ifndef GUARD_EFFECT_POINT_MODEL_ZOOM_ACCEL_H
#define GUARD_EFFECT_POINT_MODEL_ZOOM_ACCEL_H

#include "global.h"

struct PointModel;

/* Effects 41 to 48: stars around a hit, chips of purple rock. */

void fx_big_star_ring5_spread(struct PointModel *obj);
void fx_small_star_ring5_spin(struct PointModel *obj);
void fx_small_star_ring6_spin_near(struct PointModel *obj);
void fx_small_star_ring6_spin_mid(struct PointModel *obj);
void fx_small_star_ring6_spin_far(struct PointModel *obj);
void fx_small_star_ring6_spin_farthest(struct PointModel *obj);
void fx_purple_rock_spray6(struct PointModel *obj);
void fx_purple_rock_spray10(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_ZOOM_ACCEL_H */
