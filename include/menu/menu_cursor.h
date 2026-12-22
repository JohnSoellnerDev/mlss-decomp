#ifndef GUARD_MENU_MENU_CURSOR_H
#define GUARD_MENU_MENU_CURSOR_H

#include "global.h"

struct PauseMenu;

/* Cursor and reel state machines of the list and character menus, and the save window's sprites. */

u8 screen_helpers_obj_state_step(struct PauseMenu *obj);
u8 menu_cursor_state0(struct PauseMenu *obj);
u8 menu_reel_state1(struct PauseMenu *obj);
u8 char_menu_cursor_step(struct PauseMenu *obj);
u32 obj_sprite_state_step(struct PauseMenu *obj);
s32 obj_sprite_refresh(struct PauseMenu *obj);
void window_obj_create_sprites(struct PauseMenu *obj);

#endif /* GUARD_MENU_MENU_CURSOR_H */
