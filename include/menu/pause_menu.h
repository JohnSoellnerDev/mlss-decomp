#ifndef GUARD_MENU_PAUSE_MENU_H
#define GUARD_MENU_PAUSE_MENU_H

#include "global.h"

struct PauseMenu;

struct PauseMenu *pause_menu_init(struct PauseMenu *menu, u32 prio, const u8 *tag, u32 flags, s32 b,
                                  u32 flag);
void pause_menu_destroy(struct PauseMenu *menu, u32 flags);
void pause_menu_step(struct PauseMenu *menu);

#endif /* GUARD_MENU_PAUSE_MENU_H */
