#ifndef GUARD_EFFECT_POINT_MODEL_DRIFT_HOP_H
#define GUARD_EFFECT_POINT_MODEL_DRIFT_HOP_H

#include "global.h"

struct PointObj;

/* Drifting and hopping points, shrinking-offset models and spinning bursts. */

void obj_drift_y_60c0_7d08(struct PointObj *obj);
void obj_drift_y_3060_7e24(struct PointObj *obj);
void obj_drift_y_keep_7f40(struct PointObj *obj);
void obj_bounce_spin_point_8050(struct PointObj *obj);
void obj_bounce_spin16_point_81d0(struct PointObj *obj);
void obj_bounce_spin16_point_8350(struct PointObj *obj);
void obj_drift_spin_shrink_84d0(struct PointObj *obj);
void obj_spin_zoom5_863c(struct PointObj *obj);
void obj_shrink_y_offset5_88f0(struct PointObj *obj);
void obj_shrink_y_offset5_8a10(struct PointObj *obj);
void obj_shrink_y_offset5_8b30(struct PointObj *obj);
void obj_bounce_x_point_8c50(struct PointObj *obj);
void obj_bounce_x_point_8da4(struct PointObj *obj);
void obj_fall_x_spin_point_8ef8(struct PointObj *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_DRIFT_HOP_H */
