#ifndef GUARD_MENU_MENU_SCREEN_H
#define GUARD_MENU_MENU_SCREEN_H

#include "global.h"

struct GaugeCtx;
struct MenuList;
struct MenuSub;
struct StatusChild;
struct StatusObj;
struct ViewFrame;
struct ViewOwner;

/* Main menu screen (list, views and values) and the status screen opened from it. */

void menu_redraw_step(struct ViewFrame *menu);
u16 menu_item_value(void *menu, u16 amount, u8 index, u8 kind, u8 bonusMode);
void menu_cursor_update(struct MenuList *menu);
void menu_list_build(struct MenuList *menu);
void obj_view_frame(struct ViewOwner *ctx);
u8 menu_sub_is_running(struct MenuSub *menu);
void menu_sub_fade_out(struct MenuSub *obj);
void menu_sub_reset_fade(struct MenuSub *menu);
void *init_menu_sub_view(void *sub, u8 prio, u8 *data);
void menu_screen_open(u32 flags_bd, u32 flags_be);
struct StatusObj *status_obj_init(struct StatusObj *obj, u8 kind, u8 *data);
void status_obj_step_0a54(struct StatusObj *obj);
void gauge_oam_fill(struct GaugeCtx *ctx);
void status_hblank_scroll_irq(void);
void destroy_status_obj(struct StatusObj *obj, u32 taskKind);
struct StatusChild *init_status_child(struct StatusChild *obj, u8 slot, u8 *data);

#endif /* GUARD_MENU_MENU_SCREEN_H */
