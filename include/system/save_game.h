#ifndef GUARD_SYSTEM_SAVE_GAME_H
#define GUARD_SYSTEM_SAVE_GAME_H

#include "global.h"

struct AnimObj;
struct SaveMenu;
struct SaveScreen;
struct MenuHost;
struct ScreenObj;
struct SpriteListObj;
struct StatusCtx;
struct StatusView;

/* EEPROM save data, save slots, and the save screen and menu with their status views (one large atom). */

u32 area_ptr_lookup(u16 idx);
u32 area_table_lookup_081240AC(u16 entry);
void state_free(void);
void state_load(void);
u8 save_data_verify(void);
u32 save_game_flush_irq_off(u32 mode, u8 songs, u8 *out);
void save_slot(u32 mode);
u16 eeprom_store_blocks(u16 firstBlock, u16 sizeBytes);
void init_save_buffer(void);
u16 save_blocks_write(u16 firstBlock, u16 sizeBytes);
u32 save_to_eeprom(void);
u32 eeprom_save_slots(u8 *buf, u8 keepSound);
u32 save_game_flush_dma_off(u32 mode, u8 fill);
void save_game_flush_sound_off(u8 *buf, u16 offset);
u16 eeprom_write_block_muted(u32 unused0, u32 unused1, u16 block);
u32 eeprom_read_slots_setup(u8 *buf);
u32 eeprom_write_slots_setup(u8 *buf);
u8 *ptr_03000ffc_plus_1ff8(void);
u8 save_slot_in_use(void);
void set_sound_slot_modes(u8 slotMask, u8 *songs, u8 volume);
u32 sound_slots_save_reset(u8 *saved_songs);
u32 stash_sound_slots(u8 *dst, u32 value);
u32 checksum_bytes_sum(u8 *data, u16 len);
struct ScreenObj *open_screen(struct ScreenObj *obj, u8 kind, u8 *arg, u16 flags);
void close_screen(struct ScreenObj *screen, u32 kind);
void save_screen_task(struct ScreenObj *obj);
u8 obj_anim_step(struct AnimObj *obj);
void obj_build_sprite_list(struct SpriteListObj *obj);
u32 draw_list_rows(struct SaveScreen *obj, u32 oam);
void obj_redraw_box(struct SaveScreen *self);
void update_entry_flags(struct SaveScreen *obj);
void update_screen(struct SaveScreen *obj);
void *create_child_task(void *task, u8 kind, u8 *data);
u8 child_busy(struct SaveScreen *screen);
void start_child_anim(struct SaveScreen *obj, u16 colour);
void reset_child_anim(struct SaveScreen *obj);
u32 draw_slot_two_values(struct SaveScreen *obj, void *oam);
void save_slot_info(void *info, u8 slotIndex);
void draw_text_line(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette);
void fill_tile_rect(u16 *map, s32 x, s32 y, s32 width, s32 height, u16 firstTile, u8 flag);
u32 vram_tile_index(u32 addr);
s32 unpack_to_block(const u8 *src, void *dst, u32 direct);
u32 rom_table_entry(u32 idx, u32 *len_out);
void *menu_obj_open(struct MenuHost *obj, u32 kind, void *arg, s32 b);
void screen_obj_free(struct MenuHost *screen, u32 taskKind);
void save_menu_step(struct SaveMenu *obj);
u32 save_menu_update(struct SaveMenu *menu);
void screen_setup_sprites(struct SaveMenu *obj);
void *member_panel_draw(struct StatusView *view, void *oam);
void status_view_redraw(struct StatusView *view);
void window_state_update(struct StatusView *view);
void status_screen_update(struct StatusCtx *ctx);
u8 save_menu_fade_poll(struct SaveScreen *obj);
void save_menu_fade_out(struct SaveScreen *obj, u16 colour);
void save_menu_fade_in(struct SaveScreen *obj);
void *draw_two_values_dispatch(struct StatusView *view, void *oam);
void *save_menu_task_insert(void *obj, u8 kind, u8 *data);

#endif /* GUARD_SYSTEM_SAVE_GAME_H */
