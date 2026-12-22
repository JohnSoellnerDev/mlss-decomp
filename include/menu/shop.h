#ifndef GUARD_MENU_SHOP_H
#define GUARD_MENU_SHOP_H

#include "global.h"

struct MenuObj;

/* Shop screen: sell and buy lists, amount choice, gear shop cursor, sprites and item panel. */

struct MenuObj *menu_screen_init(struct MenuObj *obj, u32 prio, const void *tag, u32 flagsBD, u32 flagsBE,
                                 s32 neg);
void menu_screen_destroy(struct MenuObj *obj, u32 mode);
void menu_screen_state_step(struct MenuObj *obj);
u8 menu_list_input(struct MenuObj *obj);
u8 menu_amount_input(struct MenuObj *obj);
u8 menu_entry_cursor_step_0812D0FC(struct MenuObj *obj);
void menu_sprites_init(struct MenuObj *obj);
u16 *draw_party_panel(struct MenuObj *obj, u16 *oam);

#endif /* GUARD_MENU_SHOP_H */
