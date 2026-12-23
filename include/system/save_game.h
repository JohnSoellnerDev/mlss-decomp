#ifndef GUARD_SYSTEM_SAVE_GAME_H
#define GUARD_SYSTEM_SAVE_GAME_H

#include "global.h"

struct SaveMenu;
struct FileSelect;
struct SaveSlotInfo;
struct ScoreRecord;
struct Task;

/* EEPROM save data, save slots, and the save screen and menu with their status views (one large atom). */

u8 *area_name(u16 idx);
u8 *room_area_name(u16 entry);
void party_free(void);
void party_load(void);
u8 save_init(void);
u32 save_slot_write_at_once(u32 mode, u8 songs, u8 *out);
void save_slot_update(u32 mode);
u16 save_slot_write_blocks(u16 firstBlock, u16 sizeBytes);
void save_image_format(void);
u16 save_image_write_blocks(u16 firstBlock, u16 sizeBytes);
u32 save_options_write(void);
u32 save_record_write(struct ScoreRecord *record, u8 keepSound);
u32 eeprom_fill(u32 mode, u8 fill);
void eeprom_write_end(void *buf, u16 offset);
u16 eeprom_clear_block(u32 unused0, u32 unused1, u16 block);
u32 eeprom_read_all(void *buf);
u32 eeprom_write_all(void *buf);
struct ScoreRecord *save_record_get(void);
u8 save_slot_in_use(void);
void music_resume_players(u8 slotMask, u8 *songs, u8 volume);
u32 music_stop_players(u8 *saved_songs);
u32 music_fade_out_players(u8 *dst, u32 value);
u32 byte_sum(u8 *data, u16 len);
struct FileSelect *file_select_create(struct FileSelect *obj, u8 kind, const u8 *tag, u16 flags);
void file_select_destroy(struct FileSelect *screen, u32 kind);
void file_select_update(struct FileSelect *obj);
u8 file_select_input(struct FileSelect *obj);
void file_select_make_sprites(struct FileSelect *obj);
u16 *file_select_draw_tabs(struct FileSelect *obj, u16 *oam);
void file_select_draw_text(struct FileSelect *obj);
void file_select_load_infos(struct FileSelect *obj);
void file_select_draw(struct FileSelect *obj);
struct Task *file_select_draw_task_create(struct Task *task, u8 kind, const u8 *tag);
u8 file_select_fading(struct FileSelect *screen);
void file_select_fade_out(struct FileSelect *obj, u16 colour);
void file_select_fade_in(struct FileSelect *obj);
u16 *file_select_draw_levels(struct FileSelect *obj, u16 *oam);
void save_slot_get_info(struct SaveSlotInfo *info, u8 slotIndex);
void draw_text_line(u8 *base, u8 maxTiles, u16 x, u16 y, u8 *text, u8 palette);
void fill_tile_rect(u16 *map, s32 x, s32 y, s32 width, s32 height, u16 firstTile, u8 flag);
u32 vram_tile_index(u32 addr);
s32 unpack_to(const u8 *src, void *dst, u32 direct);
const u8 *menu_gfx_get(u32 idx, u32 *len_out);
void *save_menu_create(struct SaveMenu *obj, u32 kind, const u8 *tag, s32 b);
void save_menu_destroy(struct SaveMenu *screen, u32 taskKind);
void save_menu_update(struct SaveMenu *obj);
u32 save_menu_input(struct SaveMenu *menu);
void save_menu_make_sprites(struct SaveMenu *obj);
u16 *save_menu_draw_info(struct SaveMenu *view, u16 *oam);
void save_menu_draw_text(struct SaveMenu *view);
void save_menu_step_name(struct SaveMenu *view);
void save_menu_draw(struct Task *task);
u8 save_menu_fading(struct SaveMenu *obj);
void save_menu_fade_out(struct SaveMenu *obj, u16 colour);
void save_menu_fade_in(struct SaveMenu *obj);
u16 *save_menu_draw_levels(struct SaveMenu *view, u16 *oam);
void *save_menu_draw_task_create(struct Task *obj, u8 kind, const u8 *tag);

/* The graphics of the menus in gMenuGfx (menu_gfx_get). _LANG: one entry per language */
enum MenuGfx
{
    MENU_GFX_SPRITES, /* of the pause menu and the shop */
    MENU_GFX_SPRITES_LANG,
    MENU_GFX_SAVE_SPRITES = 6,
    MENU_GFX_LABELS_LANG,
    MENU_GFX_PAUSE_BG = 0xD,
    MENU_GFX_PAUSE_BG_LANG,
    MENU_GFX_PAUSE_PALETTES = 0x13,
    MENU_GFX_PAUSE_PALETTES_GBPLAYER,
    MENU_GFX_SAVE_BG = 0x25,
    MENU_GFX_SAVE_BG_LANG,
    MENU_GFX_SAVE_PALETTES = 0x2B,
    MENU_GFX_SAVE_PALETTES_GBPLAYER,
    MENU_GFX_SAVE_SLOT_MAP = 0x2E, /* the box of a slot without bros */
    MENU_GFX_SAVE_FRAME_MAP,
    MENU_GFX_SHOP_BG = 0x31,
    MENU_GFX_SHOP_PALETTES,
    MENU_GFX_SHOP_PALETTES_GBPLAYER
};

/* the next map starts at a multiple of its size */
#define VRAM_END_ROUND_UP(menu)                                            \
    {                                                                      \
        if (MOD((menu)->vramEnd, 0x800) != 0)                              \
            (menu)->vramEnd = DIV((menu)->vramEnd, 0x800) * 0x800 + 0x800; \
    }

#endif /* GUARD_SYSTEM_SAVE_GAME_H */
