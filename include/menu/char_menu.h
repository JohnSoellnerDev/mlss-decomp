#ifndef GUARD_MENU_CHAR_MENU_H
#define GUARD_MENU_CHAR_MENU_H

#include "global.h"

struct PauseMenu;

/* Character menu gear equip and gear lists, and the window task that hosts the menu. */

u8 char_menu_cell(u8 slotKind, u8 item, u8 member, u8 probeOnly);
u8 char_menu_list(u8 kind, u8 *out, u8 skipWorn);
u8 gear_first_bonus_stat(u8 kind, u8 idx);
u8 gear_second_bonus_stat(u8 slot, u8 bro);
s32 menu_cursor_pos(s32 points, s32 maxPoints, s32 amount);
struct PauseMenu *window_obj_init(struct PauseMenu *obj, u32 prio, const u8 *tag, u32 flags, s32 b, u32 flag);
void screen_obj_destroy(struct PauseMenu *obj, u32 flags);
void window_obj_step(struct PauseMenu *obj);

#endif /* GUARD_MENU_CHAR_MENU_H */
