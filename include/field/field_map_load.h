#ifndef GUARD_FIELD_FIELD_MAP_LOAD_H
#define GUARD_FIELD_FIELD_MAP_LOAD_H

#include "global.h"

struct FieldMap;
struct MapTile;
struct RingWipeTask;
struct RoomExit;

u8 area_get_layout(u32 unused, u16 areaIdx);
u8 area_get_area(u32 unused, u16 index);
void field_map_load_area(struct FieldMap *map, u16 areaIdx);
struct RoomExit *room_get_exits(u16 index);
u16 area_count_entries(void);
void field_map_write_scroll(struct FieldMap *map);

void field_map_load_palettes(struct FieldMap *map);
void field_map_load_layers(struct FieldMap *map);
void field_map_load_grid(struct FieldMap *map);
void field_map_load_grid_tiles(struct FieldMap *map);

void field_map_get_layer_size(struct FieldMap *map, u16 layer, u16 *width, u16 *height);
struct MapTile *field_map_get_grid_tile(struct FieldMap *map, u8 index);
struct MapTile *field_map_tile_at(struct FieldMap *map, s16 x, s16 y);
u8 field_map_tile_number_at(struct FieldMap *map, s16 x, s16 y);
void field_map_get_layer_scroll(struct FieldMap *map, u16 layer, u16 *x, u16 *y);
void field_map_clear_vram(struct FieldMap *map);

void ring_wipe_task_nop(void);
void ring_wipe_task_destroy(struct RingWipeTask *task, u32 flags);
struct RingWipeTask *ring_wipe_task_init(struct RingWipeTask *task, u8 prio, const u8 *tag);

#endif /* GUARD_FIELD_FIELD_MAP_LOAD_H */
