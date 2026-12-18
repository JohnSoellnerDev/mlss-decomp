#ifndef GUARD_MENU_CHAR_MENU_H
#define GUARD_MENU_CHAR_MENU_H

#include "global.h"

struct WindowObj;

/* Character menu gear equip and gear lists, and the window task that hosts the menu. */

u8 char_menu_cell(u8 slotKind, u8 item, u8 member, u8 probeOnly);
u8 char_menu_list(u8 kind, u8 *out, u8 skipWorn);
u8 gear_first_bonus_stat(u8 kind, u8 idx);
u8 gear_second_bonus_stat(u8 slot, u8 bro);
s32 menu_cursor_pos(s32 points, s32 maxPoints, s32 amount);
struct WindowObj *window_obj_init(struct WindowObj *obj, u32 prio, u8 *arg, u32 flags, s32 b, u32 flag);
void screen_obj_destroy(struct WindowObj *obj, u32 flags);
void window_obj_step(struct WindowObj *obj);

#endif /* GUARD_MENU_CHAR_MENU_H */
