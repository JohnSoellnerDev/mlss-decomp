#ifndef GUARD_MENU_MENU_OBJECTS_H
#define GUARD_MENU_MENU_OBJECTS_H

#include "global.h"

struct DebugMenu;
struct Task;
struct PaletteFader;
struct PaletteTest;
struct PaletteTestView;

/* Menu object tasks: per-frame menu step, palette fades, sprite slots and the palette test screen. */

void debug_menu_step(struct DebugMenu *obj);
void debug_menu_view_draw(void);
void debug_menu_destroy(struct DebugMenu *obj, u32 kind);
struct DebugMenu *debug_menu_init(struct DebugMenu *obj, u8 kind, const u8 *tag);
struct Task *debug_menu_view_init(struct Task *obj, u8 kind, const u8 *tag);
struct PaletteFader *palette_fader_init(struct PaletteFader *obj, u8 kind, const u8 *tag, u8 entryCount);
u8 palette_anim_start(struct PaletteFader *obj, u8 mode, u16 key, u8 attr, u16 unused4, u16 unused5);
u32 palette_anim_stop(struct PaletteFader *obj, u8 slotIndex, u8 restorePalette);
void palette_fade_start(struct PaletteFader *obj, u8 mode, u16 colour, u16 frames, u32 bgRows, u32 objRows,
                        u16 *extraSrc, u16 *extraDst);
u16 palette_anim_find(u32 unused, u16 key);
void palette_fader_step(struct PaletteFader *obj);
void palette_fader_blend_rows(struct PaletteFader *obj, u16 *src, u16 *dst, u16 level, u16 rows, u16 colour,
                              u8 fill);
void palette_fade_resume(struct PaletteFader *obj, u32 fade);
void palette_fade_hold(struct PaletteFader *obj);
u32 palette_fade_state(struct PaletteFader *menu);
void palette_anim_resume(struct PaletteFader *obj, u8 index);
void palette_anim_pause(struct PaletteFader *obj, u8 index);
void palette_fader_destroy(struct PaletteFader *menu, u32 taskKind);
struct PaletteTest *palette_test_init(struct PaletteTest *obj, u8 prio, const u8 *tag);
void palette_test_step(struct PaletteTest *screen);
void palette_test_view_draw(void);
void palette_test_view_toggle(struct PaletteTestView *obj);
void palette_test_destroy(struct PaletteTest *obj, u32 kind);
struct PaletteTestView *palette_test_view_init(struct PaletteTestView *obj, u8 kind, const u8 *tag);

#endif /* GUARD_MENU_MENU_OBJECTS_H */
