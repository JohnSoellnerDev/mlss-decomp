#ifndef GUARD_MENU_SCREEN_REDRAW_H
#define GUARD_MENU_SCREEN_REDRAW_H

#include "global.h"

struct BgLayer;
struct PauseMenu;

/* Per-frame drawing of menu screens: gear lists, member status page, slider, background layers,
 * transitions and page redraws. */

u16 *obj_draw_scroll_list(struct PauseMenu *obj, u16 *oam);
u16 *draw_member_status_page(struct PauseMenu *screen, u16 *oam);
u16 *screen_helpers_obj_draw_grid(struct PauseMenu *obj, u16 *oam);
u32 obj_slide_step(struct PauseMenu *obj);
u32 bg_layer_step(struct PauseMenu *screen, struct BgLayer *layer, u8 bg);
void menu_transition_step(struct PauseMenu *obj);
void screen_pending_redraw(struct PauseMenu *screen);

#endif /* GUARD_MENU_SCREEN_REDRAW_H */
