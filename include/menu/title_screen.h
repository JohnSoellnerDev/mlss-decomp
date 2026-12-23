#ifndef GUARD_MENU_TITLE_SCREEN_H
#define GUARD_MENU_TITLE_SCREEN_H

#include "global.h"

struct Logos;
struct Task;
struct TitleRecord;
struct TitleScreen;

struct TitleScreen *title_init(struct TitleScreen *title, u32 prio, const u8 *tag, u32 mode);
void title_end_intro(struct TitleScreen *title);
void title_show_menu(struct TitleScreen *title, u32 entry);
void title_irq_vblank(void);
void title_update(struct TitleScreen *title);
void title_record_update(struct TitleRecord *record);
struct TitleRecord *title_record_init(struct TitleRecord *record, u8 prio, const u8 *tag, u32 score,
                                      u8 phase);
void title_destroy(struct TitleScreen *title, u32 flags);
void logos_draw_task_update(void);
void logos_destroy(struct Logos *logos, u32 flags);
struct Task *logos_draw_task_init(struct Task *obj, u8 prio, const u8 *tag);

#endif /* GUARD_MENU_TITLE_SCREEN_H */
