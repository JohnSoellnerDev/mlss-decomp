#ifndef GUARD_MENU_SCREEN_REDRAW_H
#define GUARD_MENU_SCREEN_REDRAW_H

#include "global.h"

struct BgLayer;
struct PauseMenu;

/* Per-frame drawing of menu screens: gear lists, member status page, slider, background layers,
 * transitions and page redraws. */

u16 *pause_gear_draw(struct PauseMenu *obj, u16 *oam);
u16 *pause_status_draw(struct PauseMenu *screen, u16 *oam);
u16 *pause_map_draw_labels(struct PauseMenu *obj, u16 *oam);
u32 pause_slider_step(struct PauseMenu *obj);
u32 pause_layer_step(struct PauseMenu *screen, struct BgLayer *layer, u8 bg);
void pause_transition_step(struct PauseMenu *obj);
void pause_texts_redraw(struct PauseMenu *screen);

#endif /* GUARD_MENU_SCREEN_REDRAW_H */
