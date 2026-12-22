#ifndef GUARD_MENU_FADE_PROMPT_H
#define GUARD_MENU_FADE_PROMPT_H

#include "global.h"
#include "struct/task.h"

/* Fade-in prompt with its two-choice cursor. */
struct Fade
{
    struct Task task;
    u8 unk1C;
    u8 filler1D[0x24 - 0x1D];
    struct Task *drawTask;
    u8 choice; /* 0 or 1 */
    u8 filler29;
    u16 savedBldy; /* the blend registers from before the fade */
    u16 savedBldcnt;
    u16 darkness; /* 8.8 fixed point, from 16 down to 0 */
};

void fade_tick(struct Fade *obj);
void task_remove_noop(void);
void obj_callback_18_task_remove(struct Task *task, u32 flags);
struct Task *obj_callback_18_task_insert(struct Task *task, u8 kind, const u8 *tag);
void fade_end(struct Fade *fade);
void obj_callback_18_remove_de60(struct Fade *fade, u32 flags);
struct Fade *fade_start(struct Fade *obj, u8 kind, const u8 *tag);
s8 get_s8_28(struct Fade *fade);

#endif /* GUARD_MENU_FADE_PROMPT_H */
