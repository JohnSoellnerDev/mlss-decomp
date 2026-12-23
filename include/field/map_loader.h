#ifndef GUARD_FIELD_MAP_LOADER_H
#define GUARD_FIELD_MAP_LOADER_H

#include "global.h"

struct MapTile;

struct BattleMap;
struct RingWipe;
struct RingWipeTask;
struct GradientTask;
struct FieldMap;
struct MenuMap;
struct MapPicture;
struct RoomExit;
struct PaletteFader;

/* The maps: FieldMap is the map of a room, MapPicture the picture of a map in a menu, BattleMap the background of a
 * battle, MenuMap the map of the map menu, RingWipe the wipe between rooms. */

struct FieldMap *field_map_init(struct FieldMap *map, u8 kind, const u8 *tag, u16 selector, s16 x, s16 y,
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
void field_map_draw_wrapped_row(struct FieldMap *map, u16 layer, u16 col, u16 row, u16 dstCol, u16 dstRow);
void field_map_draw_wrapped_column(struct FieldMap *map, u16 layer, s16 col, s16 row, s16 dstCol, s16 dstRow);
void area_set_field(u32 unused, u8 field, u16 value);
void field_map_jump_to(struct FieldMap *map, u16 x, u16 y);
struct MapPicture *map_picture_init(struct MapPicture *picture, u8 prio, const u8 *tag, u16 areaIndex,
                                    u16 palette);
void map_picture_step(struct MapPicture *picture);
void map_picture_draw_layers(struct MapPicture *picture);
void map_picture_draw_metatile(struct MapPicture *picture, u16 layer, s16 col, s16 row, u16 tile);
void map_picture_load_layouts(struct MapPicture *picture);
void map_picture_load_metatiles(struct MapPicture *picture, u32 unused);
void map_picture_load_palettes(struct MapPicture *picture);
void map_picture_draw(struct MapPicture *picture);
void map_picture_destroy(struct MapPicture *picture, u32 kind);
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
void ring_wipe_task_destroy(struct RingWipeTask *task, u32 kind);
struct RingWipeTask *ring_wipe_task_init(struct RingWipeTask *task, u8 kind, const u8 *tag);
/* Old-style definition: callers pass the arguments as full words. */
struct BattleMap *battle_bg_init(struct BattleMap *map, u8 kind, const u8 *tag, u16 selector, s16 x, s16 y,
                                 struct PaletteFader *fader);
void battle_bg_step(struct BattleMap *map);
void battle_bg_draw(struct BattleMap *map);
void battle_bg_load_layouts(struct BattleMap *map);
void battle_bg_draw_layers(struct BattleMap *map);
void battle_bg_draw_metatile(struct BattleMap *map, u16 layer, s16 col, s16 row, u16 tile);
void battle_bg_load_metatiles(struct BattleMap *map);
void battle_bg_move(struct BattleMap *map, s32 x, s32 y);
void battle_bg_write_scroll(struct BattleMap *map);
void battle_bg_destroy(struct BattleMap *map, u32 kind);
void battle_bg_load_rect_anims(struct BattleMap *map);
void battle_bg_step_rect_anims(struct BattleMap *map);
void battle_bg_put_rect(struct BattleMap *const obj, u16 layer, u16 *rect);
void battle_bg_step_tile_anims(struct BattleMap *map);
void battle_bg_load_tile_anims(struct BattleMap *map);
void battle_bg_start_palette_anims(struct BattleMap *map);
void battle_bg_upload_tiles(struct BattleMap *unused, u16 tileSlot, u8 tileCount, u16 tileset);
void field_map_step_tile_anims(struct FieldMap *map);
void field_map_load_tile_anims(struct FieldMap *map);
void field_map_start_tile_anim(struct FieldMap *map, u16 animId);
void field_map_repeat_changes(struct FieldMap *map);
void field_map_make_change(struct FieldMap *map, u16 index);
void field_map_put_rect(struct FieldMap *map, u16 layer, u16 *rect);
void field_map_load_blend_anim(struct FieldMap *map);
void field_map_step_blend_anim(struct FieldMap *map);
void field_map_start_palette_anims(struct FieldMap *map);
struct GradientTask *map_gradient_init(struct GradientTask *gradient, u8 kind, const u8 *tag, u16 mapId);
void field_map_start_waves(struct FieldMap *map);
void field_map_start_growing_waves(struct FieldMap *map);
void field_map_start_full_waves(struct FieldMap *map);
void field_map_step_waves(struct FieldMap *map);
void waves_vblank_bg3(void);
void waves_vblank(void);
void field_map_stop_waves(struct FieldMap *map);
void map_gradient_vblank(void);
void map_gradient_nop(void);
void map_gradient_destroy(struct GradientTask *gradient, u32 taskKind);
void field_map_stop_palette_anim(struct FieldMap *map, u8 slot, u8 restore);
void field_map_start_palette_anim(struct FieldMap *map, u8 slot);
void field_map_put_grid_rect(struct FieldMap *map, u8 *rect);
void field_map_make_change_group(struct FieldMap *map, u16 group);
void field_map_make_changes_by_id(struct FieldMap *map, u16 id);
void field_map_set_metatiles(struct FieldMap *map, u16 first, u16 count, u16 *src);
void field_map_upload_tiles(struct FieldMap *unused, u16 vramTile, u8 tileCount, u16 frameIndex);
u32 ring_wipe_start(struct RingWipe *wipe, u8 mode);
u32 ring_wipe_step(struct RingWipe *wipe);
void ring_wipe_end(struct RingWipe *wipe);
void ring_wipe_destroy(struct RingWipe *wipe, u32 destroyFlags);
struct RingWipe *ring_wipe_init(struct RingWipe *wipe);
struct MenuMap *menu_map_init(struct MenuMap *map, u8 kind, const u8 *tag, u16 selector, u16 x, u16 y,
                              void *menu);
void menu_map_step(struct MenuMap *map);
void menu_map_load_palettes(struct MenuMap *map);
void menu_map_load_layouts(struct MenuMap *map);
void menu_map_draw_layers(struct MenuMap *map);
void menu_map_draw_metatile(struct MenuMap *map, u16 layer, s16 col, s16 row, u16 tile);
void menu_map_step_tile_anims(struct MenuMap *map);
void menu_map_clear_tile_anims(struct MenuMap *map);
void menu_map_load_tile_anims(struct MenuMap *map);
void menu_map_start_tile_anim(struct MenuMap *map, u16 entryId);
void menu_map_upload_tiles(struct MenuMap *map, u16 tileSlot, u8 tileCount, u16 tileset);
void menu_map_load_area(struct MenuMap *map, u16 areaIdx);
void menu_map_load_metatiles(struct MenuMap *map, u32 unused);
void menu_map_draw(struct MenuMap *map);
void menu_map_change(struct MenuMap *map, u16 selector);
void menu_map_destroy(struct MenuMap *map, u32 kind);

extern u16 *gGradientColors;
extern u16 *gGradientLines;

#endif /* GUARD_FIELD_MAP_LOADER_H */
