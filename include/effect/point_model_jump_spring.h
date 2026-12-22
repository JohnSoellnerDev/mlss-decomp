#ifndef GUARD_EFFECT_POINT_MODEL_JUMP_SPRING_H
#define GUARD_EFFECT_POINT_MODEL_JUMP_SPRING_H

#include "global.h"

struct PointModel;

/* Jumping and spinning point groups, and spring-turn point effects. */

void fx_small_star_ring8_hop(struct PointModel *obj);
void fx_small_star_pair_spiral_up(struct PointModel *obj);
void fx_small_flame_ball10_tumble(struct PointModel *obj);
void fx_flame_ball8_tumble(struct PointModel *obj);
void fx_flame_ball8_tumble_large(struct PointModel *obj);
void fx_small_star_ball8_tumble(struct PointModel *obj);
void fx_flame_pair_orbit_16(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_JUMP_SPRING_H */
