#ifndef GUARD_EFFECT_POINT_MODEL_ACCEL_TILT_H
#define GUARD_EFFECT_POINT_MODEL_ACCEL_TILT_H

#include "global.h"

struct PointModel;

/* Effects 92 to 101: splinters, and rings of dust and smoke on the ground. */

void fx_green_splinter_spray9(struct PointModel *obj);
void fx_purple_splinter_spray9(struct PointModel *obj);
void fx_dust_ring4_spread(struct PointModel *obj);
void fx_smoke_ring4_spread(struct PointModel *obj);
void fx_dust_ring8_spread(struct PointModel *obj);
void fx_dust_ring12_spread(struct PointModel *obj);
void fx_dust_ring12_burst(struct PointModel *obj);
void fx_smoke_sink_left(struct PointModel *obj);
void fx_smoke_sink_right(struct PointModel *obj);
void fx_small_star_spray5(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_ACCEL_TILT_H */
