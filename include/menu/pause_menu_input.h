#ifndef GUARD_MENU_PAUSE_MENU_INPUT_H
#define GUARD_MENU_PAUSE_MENU_INPUT_H

#include "global.h"

struct PauseMenu;

/* The row under the cursor on the overview */
#define PAUSE_ROW_Y(menu) ((menu)->row * 24 - ((menu)->rowCount * 8 - 0x46))

u8 pause_menu_input(struct PauseMenu *obj);
u8 pause_overview_input(struct PauseMenu *menu);
u8 pause_items_input(struct PauseMenu *menu);
u8 pause_gear_input(struct PauseMenu *menu);
u32 pause_status_input(struct PauseMenu *menu);
s32 pause_map_input(struct PauseMenu *menu);

#endif /* GUARD_MENU_PAUSE_MENU_INPUT_H */
