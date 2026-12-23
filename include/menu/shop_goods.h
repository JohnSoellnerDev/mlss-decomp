#ifndef GUARD_MENU_SHOP_GOODS_H
#define GUARD_MENU_SHOP_GOODS_H

#include "global.h"

struct ShopMenu;
struct Task;

void shop_texts_step(struct ShopMenu *menu);
u16 shop_price(struct ShopMenu *menu, u16 price, u8 rateClass, u8 wearers, u8 selling);
void shop_sell_rate_update(struct ShopMenu *menu);
void shop_sell_list_fill(struct ShopMenu *menu);
void shop_draw_task_step(struct Task *task);
bool shop_is_fading(struct ShopMenu *menu);
void shop_fade_out(struct ShopMenu *menu);
void shop_fade_in(struct ShopMenu *menu);
struct Task *shop_draw_task_init(struct Task *task, u8 prio, const u8 *tag);
void shop_open(u32 buying, u32 shop);

#endif /* GUARD_MENU_SHOP_GOODS_H */
