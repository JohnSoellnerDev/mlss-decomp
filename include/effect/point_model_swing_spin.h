#ifndef GUARD_EFFECT_POINT_MODEL_SWING_SPIN_H
#define GUARD_EFFECT_POINT_MODEL_SWING_SPIN_H

#include "global.h"

struct Point1Obj;
struct PointObj;

/* Hopping and swinging points, and spinning five-piece models that fall. */

void obj_bounce_reverse_point(struct Point1Obj *obj);
void obj_swing_point(struct Point1Obj *obj);
void obj_spin_hop_rot90_model5(struct Point1Obj *obj);
void obj_spin_hop_rot45_model5(struct Point1Obj *obj);
void obj_spin_swap_model5(struct Point1Obj *obj);
void obj_spin_tilt67_model5(struct Point1Obj *obj);
void obj_bounce_turn_point(struct Point1Obj *obj);
void obj_fall_spin_point_a(struct PointObj *obj);
void obj_fall_spin_point_b(struct PointObj *obj);
void obj_slide_speed_point(struct PointObj *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_SWING_SPIN_H */
