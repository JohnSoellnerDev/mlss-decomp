#ifndef GUARD_EFFECT_POINT_MODEL_DRIFT_GROW_H
#define GUARD_EFFECT_POINT_MODEL_DRIFT_GROW_H

#include "global.h"

struct PointModel;

/* Effects 186 to 196: flames and smoke that drift, stars that spin. */

void fx_flame_drift_shrink(struct PointModel *obj);
void fx_dark_smoke_drift_right(struct PointModel *obj);
void fx_smoke_pair_spread_far(struct PointModel *obj);
void fx_dust_pair_spread_far(struct PointModel *obj);
void fx_flame_sink_grow(struct PointModel *obj);
void fx_small_star_drift_spin(struct PointModel *obj);
void fx_star_cluster_spin(struct PointModel *obj);
void fx_big_star_circle6_spin_fast(struct PointModel *obj);
void fx_big_star_circle6_spin_slow(struct PointModel *obj);
void fx_brown_speck_ring5_converge(struct PointModel *obj);
void fx_fire_burst_grow(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_DRIFT_GROW_H */
