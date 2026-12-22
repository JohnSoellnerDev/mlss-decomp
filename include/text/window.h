#ifndef GUARD_TEXT_WINDOW_H
#define GUARD_TEXT_WINDOW_H

#include "global.h"

struct MapTile;

struct BattleMap;

struct FieldMap;

struct AnimWin;
struct MapWindow;
struct Task;
struct TextBox;
struct TextboxObj;
struct WinObj;

/* Window tasks (the map screen window, scroll clamp, window frames) and the text box task: open, step,
 * draw, place and free. */

struct MapWindow *window_create(struct MapWindow *window, u8 kind, u8 *taskData, u16 id);
void window_state_step(struct MapWindow *window);
void scene_update_sprites(u8 *obj);
void obj_emit_oam(void);
void scroll_clamp(struct MapWindow *w);
void window_free(struct MapWindow *w, u32 kind);
void window_sub_block_remove(void *block, u32 kind);
void *window_sub_block_init(void *obj, u8 kind, u8 *data);
void window_place(void *window, u16 *map, s32 x, s32 y, s32 w, s32 h, s32 vram);
void window_anim_step(struct AnimWin *win);
struct TextBox *textbox_open(struct TextBox *tb, u8 prio, u8 *tag, u32 mode);
void textbox_task_step(struct TextBox *tb);
u32 apply_display_flags(struct TextBox *tb);
void load_tiles_and_voice(struct WinObj *obj, u32 queue);
void textbox_draw_rows(struct TextBox *tb, s32 stage);
void textbox_setup_tiles(struct TextboxObj *obj);
void textbox_place(struct TextboxObj *obj);
void textbox_emit_oam(struct TextboxObj *task);
struct TextboxObj *textbox_open_scene(struct TextboxObj *obj, u8 prio, u8 *data);
void textbox_free(struct TextboxObj *obj, u32 taskKind);
void textbox_step(struct TextboxObj *obj);
struct TextboxObj *textbox_create(struct TextboxObj *obj, u32 kind, const u8 *tag);
void textbox_update(struct TextboxObj *obj);
void textbox_place_style(struct TextboxObj *obj);
void textbox_task_free(struct TextboxObj *obj, u32 kind);
void oam_emit_objects(void);
void textbox_place_rect(struct TextboxObj *obj, s32 width, s32 height);
void textbox_place_anchor(struct TextboxObj *obj, s32 w, s32 h);
void textbox_free_disable_link(struct TextboxObj *obj, u32 taskKind);
struct Task *task_descr_box_init(struct Task *obj, u8 prio, u8 *data);
struct Task *desc_child_init(struct Task *obj, u8 prio, u8 *data);

#endif /* GUARD_TEXT_WINDOW_H */
