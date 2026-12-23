/* ChoiceScreen-in prompt with its two-choice cursor. */

#include "global.h"
#include "menu/fade_prompt.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "globals.h"

extern const u8 gChoiceScreenClass[];
extern const u8 gChoiceScreenViewClass[];
extern const u8 gHeapTagChoiceScreenView[];
extern const u8 gTaskTagChoiceScreenView[];

/* One frame of the fade prompt: fades the screen in from black (darkness, written to the BLDY shadow),
 * moves the two-choice cursor (choice) with Up and Down, wrapping round, and ends the fade
 * (choice_screen_close) on A with the cursor on choice 1, or on Select. */
void choice_screen_step(struct ChoiceScreen *screen)
{
    s32 down;
    u16 newKeys;
    u16 up;
    s32 cursor;
    s8 choice;

    if (screen->darkness != 0)
    {
        screen->darkness -= 0x10;
        REG_BUF_BLDY = *(vu16 *)&screen->darkness >> 8;
    }
    newKeys = gSys.keys[0].pressed;
    up = newKeys & DPAD_UP;
    if (up != 0)
    {
        cursor = screen->choice - 1;
        screen->choice = cursor;
        if ((cursor << 24) < 0)
        {
            screen->choice = 1;
        }
    }
    else
    {
        down = DPAD_DOWN;
        down &= newKeys;
        if (down)
        {
            cursor = screen->choice + 1;
            screen->choice = cursor;
            if ((s8)cursor > 1)
            {
                // up is 0 here: wrap round to the first choice
                screen->choice = 0;
            }
        }
    }
    if ((gSys.keys[0].pressed & A_BUTTON) != 0)
    {
        choice = screen->choice;
        if (choice != 0)
        {
            if (choice == 1)
            {
                choice_screen_close(screen);
            }
        }
    }
    if ((gSys.keys[0].pressed & SELECT_BUTTON) != 0)
    {
        choice_screen_close(screen);
    }
}

/* Empty task callback: does nothing. Used where a task class needs a method that must not act. */
void choice_screen_view_draw(void)
{
}

/* Destructor of the prompt's draw task. */
void choice_screen_view_destroy(struct Task *task, u32 flags)
{
    task->vtable = gChoiceScreenViewClass;
    task_remove(task, flags);
}

/* Constructor of the prompt's draw task. */
struct Task *choice_screen_view_init(struct Task *task, u8 kind, const u8 *tag)
{
    task_insert(task, kind, tag);
    task->vtable = gChoiceScreenViewClass;
    return task;
}

/* Ends a fade: restores the BLDCNT and BLDY shadows to their values from before choice_screen_init, drops the
 * fade's task callback and removes the fade task. */
void choice_screen_close(struct ChoiceScreen *screen)
{
    REG_BUF_BLDCNT = screen->savedBldcnt;
    REG_BUF_BLDY = screen->savedBldy;
    if (screen->drawTask != NULL)
    {
        choice_screen_view_destroy(screen->drawTask, 3);
    }
    screen->drawTask = NULL;
    if (screen != NULL)
    {
        screen->task.vtable = gChoiceScreenClass;
        task_remove(&screen->task, 3);
    }
}

/* Destructor of the prompt. */
void choice_screen_destroy(struct ChoiceScreen *screen, u32 flags)
{
    screen->task.vtable = gChoiceScreenClass;
    task_remove(&screen->task, flags);
}

/* Starts a screen fade-in: saves the current BLDCNT and BLDY values in obj for choice_screen_close to restore,
 * takes the blend registers over for the fade (BLDY starts at 16 and drops each frame), and inserts the
 * fade's task object. */
struct ChoiceScreen *choice_screen_init(struct ChoiceScreen *screen, u8 kind, const u8 *tag)
{
    struct Task *task;

    task_insert(&screen->task, kind, tag);
    screen->task.vtable = gChoiceScreenClass;
    screen->unk1C = 0;
    task = choice_screen_view_init(heap_new(sizeof(struct Task), 0, gHeapTagChoiceScreenView, 0), 8,
                                   gTaskTagChoiceScreenView);
    screen->drawTask = task;
    task->parent = &screen->task;
    screen->choice = 0;
    screen->darkness = 0x1000;
    screen->savedBldcnt = REG_BUF_BLDCNT;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
    screen->savedBldy = REG_BUF_BLDY;
    REG_BUF_BLDY = 0x10;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_OBJ_ON;
    return screen;
}

/* The choice the cursor is on */
s8 choice_screen_choice(struct ChoiceScreen *screen)
{
    return screen->choice;
}
