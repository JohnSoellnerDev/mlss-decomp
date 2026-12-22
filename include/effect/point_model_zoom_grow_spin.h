#ifndef GUARD_EFFECT_POINT_MODEL_ZOOM_GROW_SPIN_H
#define GUARD_EFFECT_POINT_MODEL_ZOOM_GROW_SPIN_H

#include "global.h"

struct PointModel;

/* Sprite-list draw and the zoom-grow and zoom-spin point-model updates, with single points and four- to
 * six-piece bursts. */

void fx_puff_pair_tiny(struct PointModel *obj);
void fx_puff_pair_small(struct PointModel *obj);
void fx_puff_pair_medium(struct PointModel *obj);
void fx_puff_pair_large(struct PointModel *obj);
void fx_star_toss_shrink(struct PointModel *obj);
void fx_star_toss_shrink_flip(struct PointModel *obj);
void fx_star_circle4_spread(struct PointModel *obj);
void fx_star_pair_spread(struct PointModel *obj);
void fx_flame_wisp(struct PointModel *obj);
void fx_star_fork(struct PointModel *obj);
void fx_star_fork_flip(struct PointModel *obj);
void fx_ice_drops(struct PointModel *obj);
void fx_puff_ring5_spread(struct PointModel *obj);
void fx_star_hoop5_spin_100(struct PointModel *obj);
void fx_star_hoop5_spin_150(struct PointModel *obj);
void fx_star_hoop6_spin_200(struct PointModel *obj);
void fx_star_slide_100(struct PointModel *obj);
void fx_star_slide_100_flip(struct PointModel *obj);
void fx_star_slide_150(struct PointModel *obj);
void fx_star_slide_150_flip(struct PointModel *obj);
void fx_star_slide_200(struct PointModel *obj);
void fx_star_slide_200_flip(struct PointModel *obj);
void fx_star_rise(struct PointModel *obj);
void fx_star_rise_shrink(struct PointModel *obj);
void fx_puff_ring4_spin_125(struct PointModel *obj);
void fx_puff_ring6_spin(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_ZOOM_GROW_SPIN_H */
