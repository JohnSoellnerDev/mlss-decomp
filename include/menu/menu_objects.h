#ifndef GUARD_MENU_MENU_OBJECTS_H
#define GUARD_MENU_MENU_OBJECTS_H

#include "global.h"

struct DebugMenu;
struct Task;
struct PaletteFader;
struct PalTestScreen;
struct PalTestToggle;

/* Menu object tasks: per-frame menu step, palette fades, sprite slots and the palette test screen. */

void menu_obj_step(struct DebugMenu *obj);
void owner_method_noop(void);
void menu_obj_teardown(struct DebugMenu *obj, u32 kind);
struct DebugMenu *menu_obj_init_sprite_fade(struct DebugMenu *obj, u8 kind, const u8 *tag);
struct Task *menu_obj_insert_sprite_class(struct Task *obj, u8 kind, const u8 *tag);
struct PaletteFader *menu_obj_init(struct PaletteFader *obj, u8 kind, const u8 *tag, u8 entryCount);
u8 sprite_alloc(struct PaletteFader *obj, u8 mode, u16 key, u8 attr, u16 unused4, u16 unused5);
u32 menu_entry_refresh(struct PaletteFader *obj, u8 slotIndex, u8 restorePalette);
void display_start_fade(struct PaletteFader *obj, u8 mode, u16 colour, u16 frames, u32 bgRows, u32 objRows,
                        u16 *extraSrc, u16 *extraDst);
u16 find_entry_code(u32 unused, u16 key);
void menu_table_update(struct PaletteFader *obj);
void obj_draw_tile_rows(struct PaletteFader *obj, u16 *src, u16 *dst, u16 level, u16 rows, u16 colour,
                        u8 fill);
void display_run_update(struct PaletteFader *obj, u32 fade);
void display_save_frame_count(struct PaletteFader *obj);
u32 display_fade_running(struct PaletteFader *menu);
void menu_entry_mark_1(struct PaletteFader *obj, u8 index);
void menu_entry_mark_2(struct PaletteFader *obj, u8 index);
void menu_obj_free(struct PaletteFader *menu, u32 taskKind);
struct PalTestScreen *screen_obj_setup(struct PalTestScreen *obj, u8 prio, const u8 *tag);
void screen_obj_update(struct PalTestScreen *screen);
void run_frame_hooks(void);
void obj_toggle_1c(struct PalTestToggle *obj);
void screen_obj_release(struct PalTestScreen *obj, u32 kind);
struct PalTestToggle *screen_child_init(struct PalTestToggle *obj, u8 kind, const u8 *tag);

#endif /* GUARD_MENU_MENU_OBJECTS_H */
