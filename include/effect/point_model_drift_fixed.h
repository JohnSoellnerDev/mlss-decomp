#ifndef GUARD_EFFECT_POINT_MODEL_DRIFT_FIXED_H
#define GUARD_EFFECT_POINT_MODEL_DRIFT_FIXED_H

#include "global.h"

struct PointModel;

/* Effects 79 to 91: drifting smoke and dust, hot rocks, gathering specks. */

void fx_dust_drift_left(struct PointModel *obj);
void fx_dust_drift_right(struct PointModel *obj);
void fx_smoke_drift_left(struct PointModel *obj);
void fx_smoke_drift_right(struct PointModel *obj);
void fx_dust_slide_left(struct PointModel *obj);
void fx_smoke_hold(struct PointModel *obj);
void fx_hot_rock_spray5_high(struct PointModel *obj);
void fx_hot_rock_spray5_low(struct PointModel *obj);
void fx_speck_ring4_gather(struct PointModel *obj);
void fx_dust_ring8_spread_large(struct PointModel *obj);
void fx_smoke_hold_high(struct PointModel *obj);
void fx_dust_hold_high(struct PointModel *obj);
void fx_speck_circle8_gather(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_DRIFT_FIXED_H */
