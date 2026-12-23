#ifndef GUARD_MENU_PAUSE_MENU_PAGES_H
#define GUARD_MENU_PAUSE_MENU_PAGES_H

#include "global.h"

struct PauseMenu;

u16 *pause_overview_draw(struct PauseMenu *menu, u16 *oam);
u16 *pause_items_draw(struct PauseMenu *menu, u16 *oam);
u16 *pause_items_draw_labels(struct PauseMenu *menu, u16 *oam);

u16 *pause_gear_draw(struct PauseMenu *menu, u16 *oam);
u16 *pause_status_draw(struct PauseMenu *menu, u16 *oam);
u16 *pause_map_draw_labels(struct PauseMenu *menu, u16 *oam);

#endif /* GUARD_MENU_PAUSE_MENU_PAGES_H */
