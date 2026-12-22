#ifndef GUARD_EFFECT_POINT_MODEL_SPRING_BOUNCE_H
#define GUARD_EFFECT_POINT_MODEL_SPRING_BOUNCE_H

#include "global.h"

struct PointModel;

/* Spring-bobbing and bouncing point effects, and spinning point rings. */

void fx_flame_pair_orbit_32(struct PointModel *obj);
void fx_flame_pair_orbit_48(struct PointModel *obj);
void fx_flame_pair_orbit_64(struct PointModel *obj);
void fx_flame_pair_orbit_80(struct PointModel *obj);
void fx_flame_fly_grow(struct PointModel *obj);
void fx_flame_hop_grow(struct PointModel *obj);
void fx_leaf_ring3_spiral_up(struct PointModel *obj);
void fx_leaf_ring3_swirl_up(struct PointModel *obj);
void fx_coin_drop_bounce(struct PointModel *obj);
void fx_coin_toss_bounce(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_SPRING_BOUNCE_H */
