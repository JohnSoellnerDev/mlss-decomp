#ifndef GUARD_MENU_MENU_SCREEN_H
#define GUARD_MENU_MENU_SCREEN_H

#include "global.h"

struct ShopMenu;
struct Task;
struct Credits;

/* The shop screen (list, views and values) and the credits. */

void menu_redraw_step(struct ShopMenu *menu);
u16 menu_item_value(void *menu, u16 amount, u8 index, u8 kind, u8 bonusMode);
void menu_cursor_update(struct ShopMenu *menu);
void menu_list_build(struct ShopMenu *menu);
void obj_view_frame(struct Task *task);
u8 menu_sub_is_running(struct ShopMenu *menu);
void menu_sub_fade_out(struct ShopMenu *obj);
void menu_sub_reset_fade(struct ShopMenu *menu);
struct Task *init_menu_sub_view(struct Task *sub, u8 prio, const u8 *tag);
void menu_screen_open(u32 buying, u32 shop);
struct Credits *status_obj_init(struct Credits *obj, u8 kind, const u8 *tag);
void status_obj_step_0a54(struct Credits *obj);
void gauge_oam_fill(struct Task *task);
void status_hblank_scroll_irq(void);
void destroy_status_obj(struct Credits *obj, u32 taskKind);
struct Task *init_status_child(struct Task *obj, u8 slot, const u8 *tag);

#endif /* GUARD_MENU_MENU_SCREEN_H */
