#ifndef GUARD_EFFECT_POINT_MODEL_TILT_ZOOM_H
#define GUARD_EFFECT_POINT_MODEL_TILT_ZOOM_H

#include "global.h"

struct PointModel;

/* Zoom and tilt models and single points with fixed offsets that rise or slide. */

void fx_smoke_pair_spread_small(struct PointModel *obj);
void fx_smoke_pair_spread_wide(struct PointModel *obj);
void fx_smoke_pair_spread_wider(struct PointModel *obj);
void fx_smoke_circle8_high_fast(struct PointModel *obj);
void fx_dark_smoke_circle8_high(struct PointModel *obj);
void fx_smoke_circle8_high(struct PointModel *obj);
void fx_smoke_circle8_high_small(struct PointModel *obj);
void fx_smoke_circle8_high_slow(struct PointModel *obj);
void fx_white_disc_flash(struct PointModel *obj);
void fx_sunburst_shrink(struct PointModel *obj);
void fx_smoke_trail_small(struct PointModel *obj);
void fx_smoke_trail_large(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_TILT_ZOOM_H */
