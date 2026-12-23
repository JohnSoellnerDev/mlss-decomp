#ifndef GUARD_MENU_MENU_SCREEN_H
#define GUARD_MENU_MENU_SCREEN_H

#include "global.h"

struct ShopMenu;
struct Task;
struct Credits;

/* The shop screen (list, views and values) and the credits. */

void shop_texts_step(struct ShopMenu *menu);
u16 shop_price(struct ShopMenu *menu, u16 price, u8 rateClass, u8 wearers, u8 selling);
void shop_sell_rate_update(struct ShopMenu *menu);
void shop_sell_list_fill(struct ShopMenu *menu);
void shop_draw_task_step(struct Task *task);
u8 shop_is_fading(struct ShopMenu *menu);
void shop_fade_out(struct ShopMenu *menu);
void shop_fade_in(struct ShopMenu *menu);
struct Task *shop_draw_task_init(struct Task *task, u8 prio, const u8 *tag);
void shop_open(u32 buying, u32 shop);
struct Credits *credits_init(struct Credits *credits, u8 kind, const u8 *tag);
void credits_step(struct Credits *credits);
void credits_draw_task_step(struct Task *task);
void credits_vblank_irq(void);
void credits_destroy(struct Credits *credits, u32 taskKind);
struct Task *credits_draw_task_init(struct Task *task, u8 prio, const u8 *tag);

#endif /* GUARD_MENU_MENU_SCREEN_H */
