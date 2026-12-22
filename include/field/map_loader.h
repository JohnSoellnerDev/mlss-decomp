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

/* Map loader object: tilemap and layer loading, scroll and line-scroll drawing, tile animations, layer-3
 * edits and palette upload. */

struct FieldMap *map_obj_start(struct FieldMap *obj, u8 kind, const u8 *tag, u16 selector, s16 x, s16 y,
                               void *extra);
void obj_release_parts(struct FieldMap *obj, u32 mode);
void init_obj_bg_layers(struct FieldMap *obj);
u8 clamp_camera_to_map(struct FieldMap *obj, s16 target_x, s16 target_y);
void map_obj_slots_obj_state_step(struct FieldMap *obj);
void offset_obj_pos_by_mode(struct FieldMap *obj, u8 layer, s16 dx, s16 dy);
void obj_slots_update(struct FieldMap *obj);
void obj_slots_motion(struct FieldMap *obj);
void calc_obj_scaled_pos(struct FieldMap *obj);
void load_map_layout(struct FieldMap *obj);
void redraw_map_columns(struct FieldMap *obj);
void load_map_tilemap_layers(struct FieldMap *obj, u32 mode);
void draw_metatile_2x2(struct FieldMap *map, u16 layer, s16 col, s16 row, u16 tile);
void scroll_map_slot(struct FieldMap *obj, u16 slot, s16 a, s16 b);
void redraw_metatile_row(struct FieldMap *obj, u16 layer, s16 col, s16 row);
void redraw_metatile_column(struct FieldMap *obj, u16 layer, s16 col, s16 row);
void redraw_map_row(struct FieldMap *obj, u16 slot, u16 col, u16 row, u16 dstCol, u16 dstRow);
void redraw_map_column(struct FieldMap *map, u16 layer, s16 col, s16 row, s16 dstCol, s16 dstRow);
void map_state_set_field_by_index(u32 unused, u8 field, u16 value);
void obj_set_scroll_target(struct FieldMap *obj, u16 x, u16 y);
struct MapPicture *obj_init_task_and_buffers(struct MapPicture *obj, u8 prio, const u8 *tag, u16 areaIndex,
                                             u16 extra);
void obj_load_step(struct MapPicture *obj);
void redraw_track_tiles(struct MapPicture *obj);
void draw_metatile_pal(struct MapPicture *obj, u16 layer, s16 col, s16 row, u16 tile);
void obj_setup_track_layouts(struct MapPicture *obj);
void copy_map_layers_12(struct MapPicture *obj, u32 unused);
void obj_copy_rom_block(struct MapPicture *obj);
void obj_rebuild_map_tiles(struct MapPicture *obj);
void obj_free_buffers_and_remove(struct MapPicture *obj, u32 kind);
u8 area_entry_byte1(u32 unused, u16 areaIdx);
u8 area_table_lookup_0805A6EC(u32 unused, u16 idx);
void map_obj_draw_load_map_state(struct FieldMap *obj, u16 areaIdx);
struct RoomExit *table_083b0dac(u16 index);
u16 count_area_entries(void);
void write_scroll_shadows(struct FieldMap *obj);
void copy_rom_block_fixed_dst(struct FieldMap *obj);
void obj_reload_map(struct FieldMap *obj);
void obj_blit_tile_rows(struct FieldMap *obj);
void obj_load_rom_block_a0(struct FieldMap *obj);
void copy_track_limits(struct FieldMap *obj, u16 track, u16 *outA, u16 *outB);
struct MapTile *obj_list_entry(struct FieldMap *obj, u8 idx);
struct MapTile *tile_ptr_at(struct FieldMap *map, s16 x, s16 y);
u8 get_obj_grid_byte(struct FieldMap *map, s16 x, s16 y);
void obj_read_track_entry(struct FieldMap *obj, u16 track, u16 *outA, u16 *outB);
void obj_clear_vram(struct FieldMap *obj);
void stub_nop_destroy_08cddc68(void);
void map_obj_task_destroy(struct RingWipeTask *obj, u32 kind);
struct RingWipeTask *init_vt_08cddc68(struct RingWipeTask *obj, u8 kind, const u8 *tag);
/* Old-style definition: callers pass the arguments as full words. */
struct BattleMap *obj_setup_map_object(struct BattleMap *obj, u8 kind, const u8 *tag, u16 selector, s16 x,
                                       s16 y, void *spriteCtx);
void map_obj_update(struct BattleMap *obj);
void map_obj_draw(struct BattleMap *obj);
void map_load_chunks(struct BattleMap *loader);
void map_blit_chunks(struct BattleMap *obj);
void map_blit_tile(struct BattleMap *map, u16 layer, s16 col, s16 row, u16 tile);
void map_load_metatiles(struct BattleMap *obj);
void map_obj_set_impulse(struct BattleMap *obj, s32 x, s32 y);
void map_obj_write_scroll(struct BattleMap *obj);
void map_loader_map_obj_destroy(struct BattleMap *obj, u32 kind);
void map_anim_slots_load(struct BattleMap *obj);
void map_anim_slots_step(struct BattleMap *obj);
void map_blit_tile_rect(struct BattleMap *const obj, u16 layer, u16 *rect);
void map_anim_update(struct BattleMap *obj);
void map_anim_init(struct BattleMap *obj);
void map_loader_map_obj_setup_sprites(struct BattleMap *obj);
void map_upload_tiles(struct BattleMap *unused, u16 tileSlot, u8 tileCount, u16 tileset);
void map_anim2_update(struct FieldMap *obj);
void map_anim2_init(struct FieldMap *obj);
void map_anim2_start_0805BCCC(struct FieldMap *obj, u16 animId);
void map_check_layer3(struct FieldMap *obj);
void map_layer3_entry(struct FieldMap *obj, u16 index);
void map_put_rect(struct FieldMap *obj, u16 layer, u16 *rect);
void map_refresh_entry(struct FieldMap *obj);
void map_entry_step(struct FieldMap *obj);
void map_obj_setup_state_sprites(struct FieldMap *obj);
struct GradientTask *init_bg3_scroll_obj(struct GradientTask *obj, u8 kind, const u8 *tag, u16 mapId);
void line_scroll_init(struct FieldMap *obj);
void map_obj_init_display(struct FieldMap *obj);
void map_obj_init_display_b(struct FieldMap *obj);
void update_scanline_offsets(struct FieldMap *obj);
void bg3_line_scroll_frame(void);
void line_scroll_frame_slot(void);
void obj_stop_line_scroll(struct FieldMap *obj);
void copy_palette_head_dma(void);
void stub_nop_2_0805CF74(void);
void map_view_map_obj_destroy(struct GradientTask *obj, u32 taskKind);
void set_state_sprite_value(struct FieldMap *obj, u8 slot, u8 value);
void create_state_sprite(struct FieldMap *obj, u8 slot);
void put_layer3_rect(struct FieldMap *obj, u8 *rect);
void layer3_entries_by_group(struct FieldMap *obj, u16 group);
void layer3_entries_by_attr(struct FieldMap *obj, u16 attr);
void copy_halfwords_to_obj_buf(struct FieldMap *obj, u16 slot, u16 count, u16 *src);
void map_anim2_upload(struct FieldMap *unused, u16 vramTile, u8 tileCount, u16 frameIndex);
u32 init_bg_view(struct RingWipe *wipe, u8 mode);
u32 map_view_transition_step(struct RingWipe *wipe);
void map_obj_free_bufs(struct RingWipe *wipe);
void free_block_if_bit0(struct RingWipe *wipe, u32 destroyFlags);
struct RingWipe *clear_byte_0a(struct RingWipe *wipe);
struct MenuMap *init_map_obj(struct MenuMap *obj, u8 kind, const u8 *tag, u16 selector, u16 y, u16 x,
                             void *extra);
void map_obj_loader_step(struct MenuMap *obj);
void upload_map_palettes(struct MenuMap *obj);
void load_layer_columns(struct MenuMap *obj);
void draw_layer_metatiles(struct MenuMap *obj);
void blit_metatile(struct MenuMap *map, u16 layer, s16 col, s16 row, u16 tile);
void map_anim_slots_update(struct MenuMap *obj);
void anim_slots_clear(struct MenuMap *obj);
void anim_slots_load(struct MenuMap *obj);
void map_anim2_start_0805E018(struct MenuMap *obj, u16 entryId);
void map_anim_upload(struct MenuMap *obj, u16 tileSlot, u8 tileCount, u16 tileset);
void map_view_load_map_state(struct MenuMap *obj, u16 areaIdx);
void load_layer12_tiles(struct MenuMap *obj, u32 unused);
void load_map_view(struct MenuMap *obj);
void begin_map_load(struct MenuMap *obj, u16 sel);
void destroy_map_obj_loader(struct MenuMap *obj, u32 arg);

#endif /* GUARD_FIELD_MAP_LOADER_H */
