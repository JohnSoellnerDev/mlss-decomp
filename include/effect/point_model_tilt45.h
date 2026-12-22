#ifndef GUARD_EFFECT_POINT_MODEL_TILT45_H
#define GUARD_EFFECT_POINT_MODEL_TILT45_H

#include "global.h"

struct PointModel;

/* Points and zoom models turned 45 degrees and tilted. */

void fx_shock_ring_grow_small(struct PointModel *obj);
void fx_shock_ring_grow_large(struct PointModel *obj);
void fx_ember_circle6_spread(struct PointModel *obj);
void fx_ember_circle8_spread(struct PointModel *obj);
void fx_big_ember_circle8_spread(struct PointModel *obj);
void fx_explosion_grow(struct PointModel *obj);
void fx_fire_ring_grow_small(struct PointModel *obj);
void fx_fire_ring_grow_large(struct PointModel *obj);
void fx_flares_grow_small(struct PointModel *obj);
void fx_flares_grow_medium(struct PointModel *obj);
void fx_flares_grow_large(struct PointModel *obj);
void fx_explosion_grow_long(struct PointModel *obj);
void fx_blue_spark_ring8_spread(struct PointModel *obj);
void fx_storm_ball_flat_grow(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_TILT45_H */
