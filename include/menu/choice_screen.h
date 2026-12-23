#ifndef GUARD_MENU_CHOICE_SCREEN_H
#define GUARD_MENU_CHOICE_SCREEN_H

#include "global.h"
#include "struct/task.h"

/* A question with two choices on a black screen (choice_screen_init) */
struct ChoiceScreen
{
    struct Task task;
    u8 unused1C; /* only cleared */
    u8 filler1D[0x24 - 0x1D];
    struct Task *drawTask;
    s8 choice; /* 0 or 1 */
    u8 filler29;
    u16 savedBldy; /* the blend registers from before the fade */
    u16 savedBldcnt;
    u16 darkness; /* 8.8 fixed point, from 16 down to 0 */
};

void choice_screen_step(struct ChoiceScreen *screen);
void choice_screen_view_draw(void);
void choice_screen_view_destroy(struct Task *task, u32 flags);
struct Task *choice_screen_view_init(struct Task *task, u8 prio, const u8 *tag);
void choice_screen_close(struct ChoiceScreen *screen);
void choice_screen_destroy(struct ChoiceScreen *screen, u32 flags);
struct ChoiceScreen *choice_screen_init(struct ChoiceScreen *screen, u8 prio, const u8 *tag);
s8 choice_screen_choice(struct ChoiceScreen *screen);

#endif /* GUARD_MENU_CHOICE_SCREEN_H */
