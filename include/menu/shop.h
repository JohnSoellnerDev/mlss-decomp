#ifndef GUARD_MENU_SHOP_H
#define GUARD_MENU_SHOP_H

#include "global.h"

struct ShopMenu;

/* Shop screen: sell and buy lists, amount choice, gear shop cursor, sprites and item panel. */

struct ShopMenu *shop_menu_init(struct ShopMenu *menu, u32 prio, const u8 *tag, u32 buying, u32 shop,
                                s32 neg);
void shop_menu_destroy(struct ShopMenu *menu, u32 mode);
void shop_menu_step(struct ShopMenu *menu);
u8 shop_sell_input(struct ShopMenu *menu);
u8 shop_buy_input(struct ShopMenu *menu);
u8 shop_gear_input(struct ShopMenu *menu);
void shop_sprites_init(struct ShopMenu *menu);
u16 *shop_menu_draw(struct ShopMenu *menu, u16 *oam);

#endif /* GUARD_MENU_SHOP_H */
