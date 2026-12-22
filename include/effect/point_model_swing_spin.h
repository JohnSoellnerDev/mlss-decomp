#ifndef GUARD_EFFECT_POINT_MODEL_SWING_SPIN_H
#define GUARD_EFFECT_POINT_MODEL_SWING_SPIN_H

#include "global.h"

struct PointModel;

/* Hopping and swinging points, and spinning five-piece models that fall. */

void obj_bounce_reverse_point(struct PointModel *obj);
void obj_swing_point(struct PointModel *obj);
void obj_spin_hop_rot90_model5(struct PointModel *obj);
void obj_spin_hop_rot45_model5(struct PointModel *obj);
void obj_spin_swap_model5(struct PointModel *obj);
void obj_spin_tilt67_model5(struct PointModel *obj);
void obj_bounce_turn_point(struct PointModel *obj);
void obj_fall_spin_point_a(struct PointModel *obj);
void obj_fall_spin_point_b(struct PointModel *obj);
void obj_slide_speed_point(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_SWING_SPIN_H */
