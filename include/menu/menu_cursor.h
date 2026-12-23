#ifndef GUARD_MENU_MENU_CURSOR_H
#define GUARD_MENU_MENU_CURSOR_H

#include "global.h"

struct PauseMenu;

/* Cursor and reel state machines of the list and character menus, and the save window's sprites. */

u8 pause_menu_input(struct PauseMenu *obj);
u8 pause_overview_input(struct PauseMenu *menu);
u8 pause_items_input(struct PauseMenu *menu);
u8 pause_gear_input(struct PauseMenu *menu);
u32 pause_status_input(struct PauseMenu *menu);
s32 pause_map_input(struct PauseMenu *menu);
void pause_menu_create_sprites(struct PauseMenu *menu);

#endif /* GUARD_MENU_MENU_CURSOR_H */
