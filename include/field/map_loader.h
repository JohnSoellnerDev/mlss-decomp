#ifndef GUARD_FIELD_MAP_LOADER_H
#define GUARD_FIELD_MAP_LOADER_H

#include "global.h"

struct MapLayers;
struct MapLoaderObj;
struct MapObj;
struct MetatileMapObj;
struct ScrollObj;
struct TrackObj;

/* Map loader object: tilemap and layer loading, scroll and line-scroll drawing, tile animations, layer-3
 * edits and palette upload. */

struct MapLayers *map_obj_start(struct MapLayers *obj, s32 kind, u8 *data, s32 selector, s32 x, s32 y,
                                void *extra);
void obj_release_parts(struct MapObj *obj, u32 mode);
void init_obj_bg_layers(u8 *obj);
u8 clamp_camera_to_map(struct TrackObj *obj, s16 target_x, s16 target_y);
void map_obj_slots_obj_state_step(struct MapLoaderObj *obj);
void offset_obj_pos_by_mode(struct TrackObj *obj, u8 layer, s16 dx, s16 dy);
void obj_slots_update(struct TrackObj *obj);
void obj_slots_motion(struct TrackObj *obj);
void calc_obj_scaled_pos(struct TrackObj *obj);
void load_map_layout(u8 *obj);
void redraw_map_columns(struct MapLayers *obj);
void load_map_tilemap_layers(struct MapObj *obj, u32 mode);
void draw_metatile_2x2(struct MetatileMapObj *map, u16 layer, s16 col, s16 row, u32 tileArg);
void scroll_map_slot(struct TrackObj *obj, u16 slot, s16 a, s16 b);
void redraw_metatile_row(struct MetatileMapObj *obj, u16 slot, s16 col, s16 row);
void redraw_metatile_column(struct MetatileMapObj *obj, u16 slot, u16 col, u16 row);
void redraw_map_row(struct MapLayers *obj, u16 slot, u16 col, u16 row, u16 dstCol, u16 dstRow);
void redraw_map_column(struct MapLayers *map, u16 layer, s16 col, s16 row, s16 dstCol, s16 dstRow);
void map_state_set_field_by_index(u32 unused, u8 field, u16 value);
void obj_set_scroll_target(struct ScrollObj *obj, u16 x, u16 y);
u8 *obj_init_task_and_buffers(u8 *obj, u8 prio, u8 *arg, u16 areaIndex, u16 extra);
void obj_load_step(u8 *obj);
void redraw_track_tiles(u8 *obj);
void draw_metatile_pal(u8 *obj, u16 layer, s32 col, s32 screenRow, u16 metatileIndex);
void obj_setup_track_layouts(u8 *obj);
void copy_map_layers_12(u8 *obj, u32 unused);
void obj_copy_rom_block(u8 *obj);
void obj_rebuild_map_tiles(u8 *obj);
void obj_free_buffers_and_remove(u8 *obj, u32 kind);
u8 area_entry_byte1(u32 unused, u16 areaIdx);
u8 area_table_lookup_0805A6EC(u32 unused, u16 idx);
void map_obj_draw_load_map_state(struct MapLayers *obj, u16 areaIdx);
void *table_083b0dac(u16 index);
u16 count_area_entries(void);
void write_scroll_shadows(u8 *obj);
void copy_rom_block_fixed_dst(struct MapLoaderObj *obj);
void obj_reload_map(u8 *obj);
void obj_blit_tile_rows(u8 *obj);
void obj_load_rom_block_a0(u8 *obj);
void copy_track_limits(u8 *obj, u16 track, u16 *outA, u16 *outB);
u32 obj_list_entry(u8 *obj, u8 idx);
u32 tile_ptr_at(u8 *map, s16 x, s16 y);
u8 get_obj_grid_byte(u8 *map, s16 x, s16 y);
void obj_read_track_entry(u8 *obj, u16 track, u16 *outA, u16 *outB);
void obj_clear_vram(u8 *obj);
void stub_nop_destroy_08cddc68(void);
void map_obj_task_destroy(u8 *obj, u32 kind);
u8 *init_vt_08cddc68(u8 *obj, u8 kind, u8 *data);
/* Old-style definition: callers pass the arguments as full words. */
struct MapLoaderObj *obj_setup_map_object(struct MapLoaderObj *obj, s32 kind, u8 *data, s32 selector, s32 x,
                                          s32 y, void *spriteCtx);
void map_obj_update(struct MapLoaderObj *obj);
void map_obj_draw(u8 *obj);
void map_load_chunks(struct MapLoaderObj *loader);
void map_blit_chunks(struct MapLoaderObj *obj);
void map_blit_tile(struct MapLoaderObj *obj, u16 layer, s16 col, s16 row, u32 tile);
void map_load_metatiles(struct MapLoaderObj *obj);
void map_obj_set_impulse(struct MapLoaderObj *obj, s32 x, s32 y);
void map_obj_write_scroll(struct MapLoaderObj *obj);
void map_loader_map_obj_destroy(struct MapLoaderObj *obj, u32 kind);
void map_anim_slots_load(struct MapLoaderObj *obj);
void map_anim_slots_step(struct MapLoaderObj *obj);
void map_blit_tile_rect(struct MapLoaderObj *const obj, u16 layer, u16 *rect);
void map_anim_update(struct MapLoaderObj *obj);
void map_anim_init(struct MapLoaderObj *obj);
void map_loader_map_obj_setup_sprites(struct MapLoaderObj *obj);
void map_upload_tiles(u32 unused, u16 tileSlot, u8 tileCount, u16 tileset);
void map_anim2_update(struct MapLoaderObj *obj);
void map_anim2_init(struct MapLoaderObj *obj);
void map_anim2_start_0805BCCC(struct MapLoaderObj *obj, u16 animId);
void map_check_layer3(struct MapLoaderObj *obj);
void map_layer3_entry(struct MapLoaderObj *obj, u32 index);
void map_put_rect(struct MapLoaderObj *obj, u16 layer, u16 *rect);
void map_refresh_entry(struct MapLoaderObj *obj);
void map_entry_step(struct MapLoaderObj *obj);
void map_obj_setup_state_sprites(struct MapLoaderObj *obj);
u8 *init_bg3_scroll_obj(u8 *scroll, u8 kind, u8 *arg, u16 mapId);
void line_scroll_init(struct MapLoaderObj *obj);
void map_obj_init_display(struct MapLoaderObj *obj);
void map_obj_init_display_b(u8 *obj);
void update_scanline_offsets(u8 *obj);
void bg3_line_scroll_frame(void);
void line_scroll_frame_slot(void);
void obj_stop_line_scroll(u8 *obj);
void copy_palette_head_dma(void);
void stub_nop_2_0805CF74(void);
void map_view_map_obj_destroy(u8 *scroll, u32 taskKind);
void set_state_sprite_value(struct MapLoaderObj *obj, u8 slot, u8 value);
void create_state_sprite(struct MapLoaderObj *obj, u8 slot);
void put_layer3_rect(u8 *obj, u8 *rect);
void layer3_entries_by_group(u8 *obj, u16 group);
void layer3_entries_by_attr(u8 *obj, u16 attr);
void copy_halfwords_to_obj_buf(u8 *obj, u16 slot, u16 count, u16 *src);
void map_anim2_upload(void *unused, u16 vramTile, u8 tileCount, u16 frameIndex);
u32 init_bg_view(u8 *obj, u8 mode);
u32 map_view_transition_step(u8 *obj);
void map_obj_free_bufs(u8 *view);
void free_block_if_bit0(void *block, u32 destroyFlags);
u8 *clear_byte_0a(u8 *block);
struct MapLoaderObj *init_map_obj(struct MapLoaderObj *obj, u8 kind, u32 data, u16 selector, u16 y, u16 x,
                                  u32 extra);
void map_obj_loader_step(struct MapLoaderObj *obj);
void upload_map_palettes(u8 *obj);
void load_layer_columns(u8 *obj);
void draw_layer_metatiles(u8 *obj);
void blit_metatile(u8 *obj, u16 layer, s16 col, u16 row, u32 tileArg);
void map_anim_slots_update(u8 *obj);
void anim_slots_clear(struct MapLoaderObj *obj);
void anim_slots_load(struct MapLoaderObj *obj);
void map_anim2_start_0805E018(struct MapLoaderObj *obj, u16 entryId);
void map_anim_upload(struct MapObj *obj, u16 tileSlot, u8 tileCount, u16 tileset);
void map_view_load_map_state(struct MapObj *obj, u16 areaIdx);
void load_layer12_tiles(struct MapObj *obj, u32 unused);
void load_map_view(struct MapObj *obj);
void begin_map_load(struct MapObj *obj, u16 sel);
void destroy_map_obj_loader(struct MapObj *obj, u32 arg);

#endif /* GUARD_FIELD_MAP_LOADER_H */
