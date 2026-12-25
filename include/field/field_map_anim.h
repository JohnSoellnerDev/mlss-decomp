#ifndef GUARD_FIELD_FIELD_MAP_ANIM_H
#define GUARD_FIELD_FIELD_MAP_ANIM_H

#include "global.h"

struct FieldMap;
struct GradientTask;

void field_map_step_tile_anims(struct FieldMap *map);

void field_map_load_tile_anims(struct FieldMap *map);
void field_map_start_tile_anim(struct FieldMap *map, u16 animId);
void field_map_repeat_changes(struct FieldMap *map);
void field_map_make_change(struct FieldMap *map, u16 index);
void field_map_put_rect(struct FieldMap *map, u16 layer, u16 *rect);
void field_map_load_blend_anim(struct FieldMap *map);
void field_map_step_blend_anim(struct FieldMap *map);
void field_map_start_palette_anims(struct FieldMap *map);

struct GradientTask *map_gradient_init(struct GradientTask *gradient, u8 prio, const u8 *tag, u16 mapId);
void field_map_start_waves(struct FieldMap *map);
void field_map_start_growing_waves(struct FieldMap *map);
void field_map_start_full_waves(struct FieldMap *map);
void field_map_step_waves(struct FieldMap *map);
void waves_vblank_bg3(void);
void waves_vblank(void);
void field_map_stop_waves(struct FieldMap *map);
void map_gradient_vblank(void);
void map_gradient_nop(void);
void map_gradient_destroy(struct GradientTask *gradient, u32 flags);

void field_map_stop_palette_anim(struct FieldMap *map, u8 slot, u8 restore);
void field_map_start_palette_anim(struct FieldMap *map, u8 slot);
void field_map_put_grid_rect(struct FieldMap *map, u8 *rect);

void field_map_make_change_group(struct FieldMap *map, u16 group);
void field_map_make_changes_by_id(struct FieldMap *map, u16 id);
void field_map_set_metatiles(struct FieldMap *map, u16 first, u16 count, u16 *src);
void field_map_upload_tiles(struct FieldMap *unused, u16 vramTile, u8 tileCount, u16 frameIndex);

extern u16 *gGradientColors;
extern u16 *gGradientLines;

#endif /* GUARD_FIELD_FIELD_MAP_ANIM_H */
