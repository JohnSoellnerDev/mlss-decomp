#ifndef GUARD_EFFECT_POINT_MODEL_SPRING_BOUNCE_H
#define GUARD_EFFECT_POINT_MODEL_SPRING_BOUNCE_H

#include "global.h"

struct PointModel;

/* Spring-bobbing and bouncing point effects, and spinning point rings. */

void obj_spring_turn_points_2eb8(struct PointModel *obj);
void obj_spring_turn_points_3120(struct PointModel *obj);
void obj_spring_turn_points_3388(struct PointModel *obj);
void obj_spring_turn_points_35f0(struct PointModel *obj);
void obj_scroll_point_3858(struct PointModel *obj);
void obj_scroll_bounce_point_3978(struct PointModel *obj);
void obj_grow_turn_points_3ac0(struct PointModel *obj);
void obj_damped_zoom_turn_points_3d24(struct PointModel *obj);
void obj_bounce_point_3fb0(struct PointModel *obj);
void obj_bounce_point_40dc(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_SPRING_BOUNCE_H */
