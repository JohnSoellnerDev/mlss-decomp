#ifndef GUARD_MENU_FADE_PROMPT_H
#define GUARD_MENU_FADE_PROMPT_H

#include "global.h"

struct Fade;
struct TaskObj;

/* Fade-in prompt with its two-choice cursor. */

void fade_tick(struct Fade *obj);
void task_remove_noop(void);
void obj_callback_18_task_remove(struct TaskObj *obj, u32 flags);
struct TaskObj *obj_callback_18_task_insert(struct TaskObj *obj, u8 kind, const u8 *tag);
void fade_end(struct Fade *fade);
void obj_callback_18_remove_de60(struct TaskObj *obj, u32 kind);
struct Fade *fade_start(struct Fade *obj, u8 kind, const u8 *tag);
s8 get_s8_28(u8 *obj);

#endif /* GUARD_MENU_FADE_PROMPT_H */
