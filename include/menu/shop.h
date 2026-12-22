#ifndef GUARD_MENU_SHOP_H
#define GUARD_MENU_SHOP_H

#include "global.h"

struct ShopMenu;

/* Shop screen: sell and buy lists, amount choice, gear shop cursor, sprites and item panel. */

struct ShopMenu *menu_screen_init(struct ShopMenu *obj, u32 prio, const void *tag, u32 buying, u32 shop,
                                  s32 neg);
void menu_screen_destroy(struct ShopMenu *obj, u32 mode);
void menu_screen_state_step(struct ShopMenu *obj);
u8 menu_list_input(struct ShopMenu *obj);
u8 menu_amount_input(struct ShopMenu *obj);
u8 menu_entry_cursor_step_0812D0FC(struct ShopMenu *obj);
void menu_sprites_init(struct ShopMenu *obj);
u16 *draw_party_panel(struct ShopMenu *obj, u16 *oam);

#endif /* GUARD_MENU_SHOP_H */
