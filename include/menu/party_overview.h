#ifndef GUARD_MENU_PARTY_OVERVIEW_H
#define GUARD_MENU_PARTY_OVERVIEW_H

#include "global.h"

struct ListWindow;

/* Party overview screen and the list window drawing it uses. */

u16 *draw_party_overview(u8 *screen, u16 *oam);
u16 *draw_cursor_row(struct ListWindow *obj, u16 *oam);
u16 *obj_draw_list(struct ListWindow *obj, u16 *oam);

#endif /* GUARD_MENU_PARTY_OVERVIEW_H */
