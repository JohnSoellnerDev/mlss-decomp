#ifndef GUARD_MENU_DEBUG_MENU_H
#define GUARD_MENU_DEBUG_MENU_H

#include "global.h"

struct DebugMenu;
struct Task;

void debug_menu_step(struct DebugMenu *menu);
void debug_menu_view_draw(void);
void debug_menu_destroy(struct DebugMenu *menu, u32 flags);
struct DebugMenu *debug_menu_init(struct DebugMenu *menu, u8 prio, const u8 *tag);
struct Task *debug_menu_view_init(struct Task *obj, u8 prio, const u8 *tag);

#endif /* GUARD_MENU_DEBUG_MENU_H */
