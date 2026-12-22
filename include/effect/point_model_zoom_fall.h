#ifndef GUARD_EFFECT_POINT_MODEL_ZOOM_FALL_H
#define GUARD_EFFECT_POINT_MODEL_ZOOM_FALL_H

#include "global.h"

struct PointModel;

/* Zoom models that fall, slide or drop, using fixed table angles. */

void fx_smoke_hoop8_drift_small(struct PointModel *obj);
void fx_dust_hold(struct PointModel *obj);
void fx_dust_hoop8_spread_fast(struct PointModel *obj);
void fx_dust_hoop8_spread(struct PointModel *obj);
void fx_speck_spray5(struct PointModel *obj);
void fx_hot_rock_spray5(struct PointModel *obj);
void fx_speck_hoop8_spread_short(struct PointModel *obj);
void fx_speck_hoop8_spread_medium(struct PointModel *obj);
void fx_speck_hoop8_spread_long(struct PointModel *obj);
void fx_smoke_pair_spread(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_ZOOM_FALL_H */
