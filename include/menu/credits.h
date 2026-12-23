#ifndef GUARD_MENU_CREDITS_H
#define GUARD_MENU_CREDITS_H

#include "global.h"

struct Credits;
struct Task;

struct Credits *credits_init(struct Credits *credits, u8 kind, const u8 *tag);
void credits_step(struct Credits *credits);
void credits_draw_task_step(struct Task *task);
void credits_vblank_irq(void);
void credits_destroy(struct Credits *credits, u32 taskKind);
struct Task *credits_draw_task_init(struct Task *task, u8 prio, const u8 *tag);

#endif /* GUARD_MENU_CREDITS_H */
