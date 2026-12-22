#ifndef GUARD_TEXT_WINDOW_H
#define GUARD_TEXT_WINDOW_H

#include "global.h"

struct FieldMap;
struct WindowAnim;
struct MapWindow;
struct Task;
struct OptionsMenu;
struct FormatScreen;
struct NoticeScreen;

/* Window tasks (the map screen window, scroll clamp, window frames) and the text box task: open, step,
 * draw, place and free. */

struct MapWindow *window_create(struct MapWindow *window, u8 kind, const u8 *tag, u16 id);
void window_state_step(struct MapWindow *window);
void scene_update_sprites(struct MapWindow *window);
void obj_emit_oam(void);
void scroll_clamp(struct MapWindow *window);
void window_free(struct MapWindow *window, u32 kind);
void window_sub_block_remove(struct Task *block, u32 kind);
void *window_sub_block_init(void *obj, u8 kind, const u8 *tag);
void window_place(struct WindowAnim *window, u16 *map, s32 x, s32 y, s32 w, s32 h, s32 vram);
void window_anim_step(struct WindowAnim *win);
struct OptionsMenu *textbox_open(struct OptionsMenu *menu, u8 prio, const u8 *tag, u32 mode);
void textbox_task_step(struct OptionsMenu *menu);
u32 apply_display_flags(struct OptionsMenu *menu);
void load_tiles_and_voice(struct OptionsMenu *menu, u32 queue);
void textbox_draw_rows(struct OptionsMenu *menu, s32 stage);
void textbox_setup_tiles(struct OptionsMenu *menu);
void textbox_place(struct OptionsMenu *menu);
void textbox_emit_oam(struct Task *task);
struct FormatScreen *textbox_open_scene(struct FormatScreen *screen, u8 prio, const u8 *tag);
void textbox_free(struct FormatScreen *screen, u32 taskKind);
void textbox_step(struct FormatScreen *screen);
struct NoticeScreen *textbox_create(struct NoticeScreen *screen, u32 kind, const u8 *tag);
void textbox_update(struct NoticeScreen *screen);
void textbox_place_style(struct NoticeScreen *screen);
void textbox_task_free(struct NoticeScreen *screen, u32 kind);
void oam_emit_objects(void);
void textbox_place_rect(struct FormatScreen *screen, s32 width, s32 height);
void textbox_place_anchor(struct OptionsMenu *menu, s32 w, s32 h);
void textbox_free_disable_link(struct OptionsMenu *menu, u32 taskKind);
struct Task *task_descr_box_init(struct Task *obj, u8 prio, const u8 *tag);
struct Task *desc_child_init(struct Task *obj, u8 prio, const u8 *tag);

#endif /* GUARD_TEXT_WINDOW_H */
