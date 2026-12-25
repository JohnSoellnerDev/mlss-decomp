#ifndef GUARD_FIELD_FIELD_MAP_H
#define GUARD_FIELD_FIELD_MAP_H

#include "global.h"

struct FieldMap;
struct PaletteFader;

struct FieldMap *field_map_init(struct FieldMap *map, u8 prio, const u8 *tag, u16 selector, s16 x, s16 y,
                                struct PaletteFader *fader);
void field_map_destroy(struct FieldMap *map, u32 mode);
void field_map_reload_vram(struct FieldMap *map);
u8 field_map_aim_camera(struct FieldMap *map, s16 x, s16 y);
void field_map_step(struct FieldMap *map);

void field_map_move_layer(struct FieldMap *map, u8 layer, s16 dx, s16 dy);
void field_map_scroll_layers(struct FieldMap *map);
void field_map_drift_layers(struct FieldMap *map);
void field_map_place_layers(struct FieldMap *map);

void field_map_load_layouts(struct FieldMap *map);
void field_map_draw_layers(struct FieldMap *map);
void field_map_load_metatiles(struct FieldMap *map, u32 mode);
void field_map_draw_metatile(struct FieldMap *map, u16 layer, s16 col, s16 row, u16 tile);

void field_map_scroll_layer(struct FieldMap *map, u16 layer, s16 dx, s16 dy);
void field_map_draw_row(struct FieldMap *map, u16 layer, s16 col, s16 row);
void field_map_draw_column(struct FieldMap *map, u16 layer, s16 col, s16 row);
void field_map_draw_wrapped_row(struct FieldMap *map, u16 layer, s16 col, s16 row, s16 dstCol, s16 dstRow);
void field_map_draw_wrapped_column(struct FieldMap *map, u16 layer, s16 col, s16 row, s16 dstCol, s16 dstRow);

void area_set_field(u32 unused, u8 field, u16 value);
void field_map_jump_to(struct FieldMap *map, u16 x, u16 y);

#endif /* GUARD_FIELD_FIELD_MAP_H */
