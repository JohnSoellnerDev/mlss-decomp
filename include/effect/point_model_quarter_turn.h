#ifndef GUARD_EFFECT_POINT_MODEL_QUARTER_TURN_H
#define GUARD_EFFECT_POINT_MODEL_QUARTER_TURN_H

#include "global.h"

struct PointModel;

/* Zoom bursts turned by a quarter turn, and rings of sprites that spin and shrink. */

void fx_small_star_ring6_hop(struct PointModel *obj);
void fx_small_star_circle8_gather(struct PointModel *obj);
void fx_small_star_circle8_pulse(struct PointModel *obj);
void fx_small_star_ring8_pulse(struct PointModel *obj);
void fx_small_star_circle10_spread(struct PointModel *obj);
void fx_small_star_ring10_spread(struct PointModel *obj);
void fx_small_star_circle8_implode(struct PointModel *obj);
void fx_small_star_ring8_implode(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_QUARTER_TURN_H */
