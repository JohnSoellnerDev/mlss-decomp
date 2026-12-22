#ifndef GUARD_EFFECT_POINT_MODEL_BOUNCE_TURN_H
#define GUARD_EFFECT_POINT_MODEL_BOUNCE_TURN_H

#include "global.h"

struct PointModel;

/* Bouncing zoom models and spinning scroll, offset and zoom-turn point models. */

void fx_rock_ring4_bounce_high(struct PointModel *obj);
void fx_rock_ring4_bounce_low(struct PointModel *obj);
void fx_orb_ring4_rise(struct PointModel *obj);
void fx_orb_ring4_turn(struct PointModel *obj);
void fx_orb_ring4_sink_right(struct PointModel *obj);
void fx_orb_ring4_rise_left(struct PointModel *obj);
void fx_smoke_hoop8_drift_large(struct PointModel *obj);
void fx_smoke_hoop8_drift_medium(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_BOUNCE_TURN_H */
