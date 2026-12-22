#ifndef GUARD_EFFECT_POINT_MODEL_HEIGHT_TURN_H
#define GUARD_EFFECT_POINT_MODEL_HEIGHT_TURN_H

#include "global.h"

struct PointModel;

/* Effects 149 to 161: energy orbs, bubbles, clouds of smoke and dust. */

void fx_pink_orb_charge(struct PointModel *obj);
void fx_pink_orb_burst(struct PointModel *obj);
void fx_small_star_circle4_spread(struct PointModel *obj);
void fx_bubble_rise_large(struct PointModel *obj);
void fx_bubble_rise_medium(struct PointModel *obj);
void fx_bubble_rise_small(struct PointModel *obj);
void fx_bubble_drop_large(struct PointModel *obj);
void fx_bubble_drop_medium(struct PointModel *obj);
void fx_bubble_drop_small(struct PointModel *obj);
void fx_smoke_circle8_spread(struct PointModel *obj);
void fx_smoke_circle4_spread(struct PointModel *obj);
void fx_dust_circle8_spread(struct PointModel *obj);
void fx_dust_circle4_spread(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_HEIGHT_TURN_H */
