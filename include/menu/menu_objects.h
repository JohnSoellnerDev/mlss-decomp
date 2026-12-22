#ifndef GUARD_MENU_MENU_OBJECTS_H
#define GUARD_MENU_MENU_OBJECTS_H

#include "global.h"

struct MenuSpriteObj;
struct MenuTable;
struct PaletteFadeObj;
struct PalTestScreen;

/* Menu object tasks: per-frame menu step, palette fades, sprite slots and the palette test screen. */

void menu_obj_step(struct MenuSpriteObj *obj);
void owner_method_noop(void);
void menu_obj_teardown(struct MenuSpriteObj *obj, u32 kind);
struct MenuSpriteObj *menu_obj_init_sprite_fade(struct MenuSpriteObj *obj, u8 kind, const void *tag);
struct MenuSpriteObj *menu_obj_insert_sprite_class(struct MenuSpriteObj *obj, u8 kind, const void *tag);
struct MenuTable *menu_obj_init(struct MenuTable *obj, u8 kind, const u8 *tag, u8 entryCount);
u8 sprite_alloc(struct MenuTable *obj, u8 mode, u16 key, u8 attr, u16 unused4, u16 unused5);
u32 menu_entry_refresh(struct MenuTable *obj, u8 slotIndex, u8 restorePalette);
void display_start_fade(struct MenuTable *obj, u8 mode, u16 colour, u32 frames, u32 bgRows, u32 objRows,
                        s32 extraSrc, s32 extraDst);
u32 find_entry_code(u32 unused, u32 key);
void menu_table_update(struct MenuTable *obj);
void obj_draw_tile_rows(struct PaletteFadeObj *obj, u8 *src, u8 *dst, u16 level, u16 rows, u16 colour,
                        u8 fill);
void display_run_update(struct MenuTable *obj, u32 fade);
void display_save_frame_count(struct MenuTable *obj);
u32 display_fade_running(struct MenuTable *menu);
void menu_entry_mark_1(struct MenuTable *obj, u8 index);
void menu_entry_mark_2(struct MenuTable *obj, u8 index);
void menu_obj_free(struct MenuTable *menu, u32 taskKind);
struct PalTestScreen *screen_obj_setup(struct PalTestScreen *obj, u8 prio, u8 *arg);
void screen_obj_update(struct PalTestScreen *screen);
void run_frame_hooks(void);
void obj_toggle_1c(struct MenuSpriteObj *obj);
void screen_obj_release(struct PalTestScreen *obj, u32 kind);
struct MenuSpriteObj *screen_child_init(struct MenuSpriteObj *obj, u8 kind, u8 *data);

#endif /* GUARD_MENU_MENU_OBJECTS_H */
