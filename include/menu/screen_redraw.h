#ifndef GUARD_MENU_SCREEN_REDRAW_H
#define GUARD_MENU_SCREEN_REDRAW_H

#include "global.h"

struct BgLayer;
struct GridWindow;
struct MenuScreen;
struct ScrollWindow;
struct StatusScreen;

/* Per-frame drawing of menu screens: gear lists, member status page, slider, background layers,
 * transitions and page redraws. */

u16 *obj_draw_scroll_list(struct ScrollWindow *obj, u16 *oam);
u16 *draw_member_status_page(struct StatusScreen *screen, u16 *oam);
u16 *screen_helpers_obj_draw_grid(struct GridWindow *obj, u16 *oam);
u32 obj_slide_step(struct MenuScreen *obj);
u32 bg_layer_step(struct MenuScreen *screen, struct BgLayer *layer, u8 bg);
void menu_transition_step(struct MenuScreen *obj);
void screen_pending_redraw(struct MenuScreen *screen);

#endif /* GUARD_MENU_SCREEN_REDRAW_H */
