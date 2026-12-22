#ifndef GUARD_EFFECT_POINT_MODEL_REM_STEP_H
#define GUARD_EFFECT_POINT_MODEL_REM_STEP_H

#include "global.h"

struct PointModel;

/* Points and zoom models that shrink by a stepped remainder. */

void fx_green_spark_circle4_spread_1(struct PointModel *obj);
void fx_red_spark_circle4_spread_1(struct PointModel *obj);
void fx_gold_twinkle_circle6_spread(struct PointModel *obj);
void fx_gold_rays_shrink(struct PointModel *obj);
void fx_gold_flash_shrink_large(struct PointModel *obj);
void fx_green_spark_circle4_spread_2(struct PointModel *obj);
void fx_red_spark_circle4_spread_2(struct PointModel *obj);
void fx_gold_twinkle_circle8_spread(struct PointModel *obj);
void fx_white_rays_shrink(struct PointModel *obj);
void fx_white_ring_shrink(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_REM_STEP_H */
