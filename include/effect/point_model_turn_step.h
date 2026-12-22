#ifndef GUARD_EFFECT_POINT_MODEL_TURN_STEP_H
#define GUARD_EFFECT_POINT_MODEL_TURN_STEP_H

#include "global.h"

struct PointModel;

/* Effects 245 to 256: the yellow hit flash, drops, turning discs. */

void fx_white_twinkle_circle4_turn(struct PointModel *obj);
void fx_gold_twinkle_circle4_turn(struct PointModel *obj);
void fx_yellow_rays_shrink(struct PointModel *obj);
void fx_yellow_flash_shrink(struct PointModel *obj);
void fx_yellow_spark_circle8_spread(struct PointModel *obj);
void fx_yellow_twinkle_circle8_spread(struct PointModel *obj);
void fx_green_smoke_ring4_spread(struct PointModel *obj);
void fx_red_drops(struct PointModel *obj);
void fx_blue_drops(struct PointModel *obj);
void fx_blue_disc_spin_shrink(struct PointModel *obj);
void fx_red_disc_spin_grow(struct PointModel *obj);
void fx_star_twins_shrink_125(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_TURN_STEP_H */
