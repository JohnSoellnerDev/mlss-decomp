#ifndef GUARD_MENU_PAUSE_MENU_SLIDES_H
#define GUARD_MENU_PAUSE_MENU_SLIDES_H

#include "global.h"

struct BgLayer;
struct PauseMenu;

u32 pause_slider_step(struct PauseMenu *menu);
u32 pause_layer_step(struct PauseMenu *menu, struct BgLayer *layer, u8 bg);
void pause_transition_step(struct PauseMenu *menu);

#endif /* GUARD_MENU_PAUSE_MENU_SLIDES_H */
