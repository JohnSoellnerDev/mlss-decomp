#ifndef GUARD_EFFECT_POINT_MODEL_SHRINK_OAM_H
#define GUARD_EFFECT_POINT_MODEL_SHRINK_OAM_H

#include "global.h"

struct PointModel;

/* Zoom and shrink point-model effects in their OAM size variants, with the spawn functions for the zoom
 * and shrink effects. */

void obj_point_shrink_5b20(struct PointModel *obj);
void obj_point_shrink140_5c34(struct PointModel *obj);
void obj_point_shrink180_5d48(struct PointModel *obj);
void obj_point_shrink1c0_5e5c(struct PointModel *obj);
void obj_zoom_spin5_size100_5f70(struct PointModel *obj);
void obj_zoom_spin5_size1c0_6260(struct PointModel *obj);
void obj_zoom_spin5_size200_6550(struct PointModel *obj);
void obj_zoom_spin5_size140_683c(struct PointModel *obj);
void obj_zoom_spin4_size180_6b24(struct PointModel *obj);
void obj_zoom_spin5_6e14(struct PointModel *obj);
void obj_zoom_spin5_7104(struct PointModel *obj);
void obj_zoom_spin5_736c(struct PointModel *obj);
void obj_zoom_spin6_75d4(struct PointModel *obj);
void spawn_obj_zoom_spin6_75d4(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_spin5_736c(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_spin5_7104(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_spin5_6e14(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_spin4_size180_6b24(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_spin5_size140_683c(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_spin5_size200_6550(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_spin5_size1c0_6260(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_spin5_size100_5f70(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_shrink1c0_5e5c(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_shrink180_5d48(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_shrink140_5c34(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_shrink_5b20(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_tilt6_58c0(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_spin4_55d0(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_shrink_wide_54b8(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_fixed_53c4(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_shrink200_52b0(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_shrink200_519c(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_shrink180_5088(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_shrink180_4f74(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_shrink_4e60(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_shrink_4d4c(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_spin6_4a70(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_spin5_4794(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_spin5_44b8(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_tilt5_42d8(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_fixed_41d8(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_fixed_40d8(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_fixed_3fd8(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_fixed_3ed8(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_grow2_3d00(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_spin4_3a98(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_shrink180_3978(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_point_shrink180_3858(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_grow2_3678(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_obj_zoom_grow2_3494(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_sprite_list_draw_copy(u32 x, u32 y, u32 z, u32 mirrored);
void spawn_sprite_list_draw(u32 x, u32 y, u32 z, u32 mirrored);
void obj_point_grow_814c(struct PointModel *obj);

#endif /* GUARD_EFFECT_POINT_MODEL_SHRINK_OAM_H */
