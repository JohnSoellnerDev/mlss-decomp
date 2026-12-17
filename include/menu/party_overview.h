#ifndef GUARD_MENU_PARTY_OVERVIEW_H
#define GUARD_MENU_PARTY_OVERVIEW_H

#include "global.h"

struct ListWindow;

/* Party overview screen and the list window drawing it uses. */

u32 draw_party_overview(u8 *screen, u32 oam);
u32 draw_cursor_row(struct ListWindow *obj, u32 oam);
u32 obj_draw_list(struct ListWindow *obj, u32 oam);

#endif /* GUARD_MENU_PARTY_OVERVIEW_H */
