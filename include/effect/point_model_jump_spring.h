#ifndef GUARD_EFFECT_POINT_MODEL_JUMP_SPRING_H
#define GUARD_EFFECT_POINT_MODEL_JUMP_SPRING_H

#include "global.h"

struct PointObj;

/* Jumping and spinning point groups, and spring-turn point effects. */

void obj_jump_zoom_turn_points_1cb8(struct PointObj *obj);
void obj_rise_turn_points_1f4c(struct PointObj *obj);
void obj_grow_spin_points_2180(struct PointObj *obj);
void obj_grow_spin_points_2428(struct PointObj *obj);
void obj_grow_spin_points_26d0(struct PointObj *obj);
void obj_grow_spin_points_2980(struct PointObj *obj);
void obj_spring_turn_points_2c50(struct PointObj *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_JUMP_SPRING_H */
