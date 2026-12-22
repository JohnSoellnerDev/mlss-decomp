#ifndef GUARD_MENU_PARTY_OVERVIEW_H
#define GUARD_MENU_PARTY_OVERVIEW_H

#include "global.h"

struct PauseMenu;

/* Party overview screen and the list window drawing it uses. */

u16 *pause_overview_draw(struct PauseMenu *screen, u16 *oam);
u16 *pause_items_draw(struct PauseMenu *obj, u16 *oam);
u16 *pause_items_draw_labels(struct PauseMenu *obj, u16 *oam);

#endif /* GUARD_MENU_PARTY_OVERVIEW_H */
