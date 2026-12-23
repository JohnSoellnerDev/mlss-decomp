#ifndef GUARD_MENU_SAVE_MENU_H
#define GUARD_MENU_SAVE_MENU_H

#include "global.h"

struct SaveMenu;
struct Task;

void *save_menu_create(struct SaveMenu *obj, u32 kind, const u8 *tag, s32 b);
void save_menu_destroy(struct SaveMenu *screen, u32 taskKind);
void save_menu_update(struct SaveMenu *obj);
bool save_menu_input(struct SaveMenu *menu);
void save_menu_make_sprites(struct SaveMenu *obj);
u16 *save_menu_draw_info(struct SaveMenu *view, u16 *oam);
void save_menu_draw_text(struct SaveMenu *view);
void save_menu_step_name(struct SaveMenu *view);
void save_menu_draw(struct Task *task);
bool save_menu_fading(struct SaveMenu *obj);
void save_menu_fade_out(struct SaveMenu *obj, u16 colour);
void save_menu_fade_in(struct SaveMenu *obj);
u16 *save_menu_draw_levels(struct SaveMenu *view, u16 *oam);
void *save_menu_draw_task_create(struct Task *obj, u8 kind, const u8 *tag);

#endif /* GUARD_MENU_SAVE_MENU_H */
