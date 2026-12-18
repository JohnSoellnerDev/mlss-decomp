#ifndef GUARD_MENU_MENU_CURSOR_H
#define GUARD_MENU_MENU_CURSOR_H

#include "global.h"

struct SpriteWindow;
struct WindowObj;

/* Cursor and reel state machines of the list and character menus, and the save window's sprites. */

u8 screen_helpers_obj_state_step(struct WindowObj *obj);
u8 menu_cursor_state0(struct WindowObj *obj);
u8 menu_reel_state1(struct WindowObj *obj);
u8 char_menu_cursor_step(struct WindowObj *obj);
u32 obj_sprite_state_step(struct WindowObj *obj);
s32 obj_sprite_refresh(struct WindowObj *obj);
void window_obj_create_sprites(struct SpriteWindow *obj);

#endif /* GUARD_MENU_MENU_CURSOR_H */
