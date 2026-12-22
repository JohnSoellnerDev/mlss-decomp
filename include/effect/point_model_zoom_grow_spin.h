#ifndef GUARD_EFFECT_POINT_MODEL_ZOOM_GROW_SPIN_H
#define GUARD_EFFECT_POINT_MODEL_ZOOM_GROW_SPIN_H

#include "global.h"

struct PointModel;

/* Sprite-list draw and the zoom-grow and zoom-spin point-model updates, with single points and four- to
 * six-piece bursts. */

void sprite_list_draw(struct PointModel *obj);
void sprite_list_draw_copy(struct PointModel *obj);
void obj_zoom_grow2_3494(struct PointModel *obj);
void obj_zoom_grow2_3678(struct PointModel *obj);
void obj_point_shrink180_3858(struct PointModel *obj);
void obj_point_shrink180_3978(struct PointModel *obj);
void obj_zoom_spin4_3a98(struct PointModel *obj);
void obj_zoom_grow2_3d00(struct PointModel *obj);
void obj_point_fixed_3ed8(struct PointModel *obj);
void obj_point_fixed_3fd8(struct PointModel *obj);
void obj_point_fixed_40d8(struct PointModel *obj);
void obj_point_fixed_41d8(struct PointModel *obj);
void obj_zoom_tilt5_42d8(struct PointModel *obj);
void obj_zoom_spin5_44b8(struct PointModel *obj);
void obj_zoom_spin5_4794(struct PointModel *obj);
void obj_zoom_spin6_4a70(struct PointModel *obj);
void obj_point_shrink_4d4c(struct PointModel *obj);
void obj_point_shrink_4e60(struct PointModel *obj);
void obj_point_shrink180_4f74(struct PointModel *obj);
void obj_point_shrink180_5088(struct PointModel *obj);
void obj_point_shrink200_519c(struct PointModel *obj);
void obj_point_shrink200_52b0(struct PointModel *obj);
void obj_point_fixed_53c4(struct PointModel *obj);
void obj_point_shrink_wide_54b8(struct PointModel *obj);
void obj_zoom_spin4_55d0(struct PointModel *obj);
void obj_zoom_tilt6_58c0(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_ZOOM_GROW_SPIN_H */
