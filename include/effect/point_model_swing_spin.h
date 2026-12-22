#ifndef GUARD_EFFECT_POINT_MODEL_SWING_SPIN_H
#define GUARD_EFFECT_POINT_MODEL_SWING_SPIN_H

#include "global.h"

struct PointModel;

/* Effects 162 to 171: falling leaves, spinning stars, a wand and wings that are lost. */

void fx_leaf_flutter(struct PointModel *obj);
void fx_leaf_swing(struct PointModel *obj);
void fx_small_star_ring5_spin_side(struct PointModel *obj);
void fx_small_star_ring5_spin_slanted(struct PointModel *obj);
void fx_small_star_ring5_spin_upright(struct PointModel *obj);
void fx_small_star_hoop5_spin(struct PointModel *obj);
void fx_wand_bounce_away(struct PointModel *obj);
void fx_wing_fall_right(struct PointModel *obj);
void fx_wing_fall_left(struct PointModel *obj);
void fx_bubble_spout_large(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_SWING_SPIN_H */
