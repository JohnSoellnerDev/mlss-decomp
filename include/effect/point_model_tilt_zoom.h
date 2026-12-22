#ifndef GUARD_EFFECT_POINT_MODEL_TILT_ZOOM_H
#define GUARD_EFFECT_POINT_MODEL_TILT_ZOOM_H

#include "global.h"

struct PointModel;

/* Zoom and tilt models and single points with fixed offsets that rise or slide. */

void obj_tilt_zoom2_oam_c0_baf4(struct PointModel *obj);
void obj_tilt_zoom2_bcd4(struct PointModel *obj);
void obj_tilt_zoom2_bea8(struct PointModel *obj);
void obj_model8_zoom_c07c(struct PointModel *obj);
void obj_model8_zoom_c274(struct PointModel *obj);
void obj_model8_zoom_c46c(struct PointModel *obj);
void obj_model8_zoom_oam_190_c664(struct PointModel *obj);
void obj_model8_zoom_oam_180_c85c(struct PointModel *obj);
void obj_point_fixed_ca54(struct PointModel *obj);
void obj_point_shrink_cb70(struct PointModel *obj);
void obj_point_slide_x_oam_a0_cc8c(struct PointModel *obj);
void obj_point_slide_x_oam_160_cd9c(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_TILT_ZOOM_H */
