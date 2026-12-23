#ifndef GUARD_MENU_CHAR_MENU_H
#define GUARD_MENU_CHAR_MENU_H

#include "global.h"

struct PauseMenu;

/* Character menu gear equip and gear lists, and the window task that hosts the menu. */

u8 gear_equip(u8 slotKind, u8 item, u8 member, u8 probeOnly);
u8 gear_list_fill(u8 kind, u8 *out, u8 skipWorn);
u8 gear_first_bonus_stat(u8 kind, u8 idx);
u8 gear_second_bonus_stat(u8 slot, u8 bro);
s32 points_restored(s32 points, s32 maxPoints, s32 amount);
struct PauseMenu *pause_menu_init(struct PauseMenu *menu, u32 prio, const u8 *tag, u32 flags, s32 b,
                                  u32 flag);
void pause_menu_destroy(struct PauseMenu *menu, u32 flags);
void pause_menu_step(struct PauseMenu *menu);

#endif /* GUARD_MENU_CHAR_MENU_H */
