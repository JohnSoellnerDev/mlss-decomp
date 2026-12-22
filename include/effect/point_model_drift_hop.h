#ifndef GUARD_EFFECT_POINT_MODEL_DRIFT_HOP_H
#define GUARD_EFFECT_POINT_MODEL_DRIFT_HOP_H

#include "global.h"

struct PointModel;

/* Drifting and hopping points, shrinking-offset models and spinning bursts. */

void obj_drift_y_60c0_7d08(struct PointModel *obj);
void obj_drift_y_3060_7e24(struct PointModel *obj);
void obj_drift_y_keep_7f40(struct PointModel *obj);
void obj_bounce_spin_point_8050(struct PointModel *obj);
void obj_bounce_spin16_point_81d0(struct PointModel *obj);
void obj_bounce_spin16_point_8350(struct PointModel *obj);
void obj_drift_spin_shrink_84d0(struct PointModel *obj);
void obj_spin_zoom5_863c(struct PointModel *obj);
void obj_shrink_y_offset5_88f0(struct PointModel *obj);
void obj_shrink_y_offset5_8a10(struct PointModel *obj);
void obj_shrink_y_offset5_8b30(struct PointModel *obj);
void obj_bounce_x_point_8c50(struct PointModel *obj);
void obj_bounce_x_point_8da4(struct PointModel *obj);
void obj_fall_x_spin_point_8ef8(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_DRIFT_HOP_H */
