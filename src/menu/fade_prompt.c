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
void choice_screen_step(struct ChoiceScreen *obj)
{
    s32 down;
    u16 newKeys;
    u16 up;
    s32 cursor;
    s8 choice;

    if (obj->darkness != 0)
    {
        obj->darkness -= 0x10;
        REG_BUF_BLDY = *(vu16 *)&obj->darkness >> 8;
    }
    newKeys = gSys.keys[0].pressed;
    up = newKeys & DPAD_UP;
    if (up != 0)
    {
        cursor = obj->choice - 1;
        obj->choice = cursor;
        if ((cursor << 24) < 0)
        {
            obj->choice = 1;
        }
    }
    else
    {
        down = DPAD_DOWN;
        down &= newKeys;
        if (down)
        {
            cursor = obj->choice + 1;
            obj->choice = cursor;
            if ((s8)cursor > 1)
            {
                // up is 0 here: wrap round to the first choice
                obj->choice = 0;
            }
        }
    }
    if ((gSys.keys[0].pressed & A_BUTTON) != 0)
    {
        choice = obj->choice;
        if (choice != 0)
        {
            if (choice == 1)
            {
                choice_screen_close(obj);
            }
        }
    }
    if ((gSys.keys[0].pressed & SELECT_BUTTON) != 0)
    {
        choice_screen_close(obj);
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
void choice_screen_close(struct ChoiceScreen *fade)
{
    REG_BUF_BLDCNT = fade->savedBldcnt;
    REG_BUF_BLDY = fade->savedBldy;
    if (fade->drawTask != NULL)
    {
        choice_screen_view_destroy(fade->drawTask, 3);
    }
    fade->drawTask = NULL;
    if (fade != NULL)
    {
        fade->task.vtable = gChoiceScreenClass;
        task_remove(&fade->task, 3);
    }
}

/* Destructor of the prompt. */
void choice_screen_destroy(struct ChoiceScreen *fade, u32 flags)
{
    fade->task.vtable = gChoiceScreenClass;
    task_remove(&fade->task, flags);
}

/* Starts a screen fade-in: saves the current BLDCNT and BLDY values in obj for choice_screen_close to restore,
 * takes the blend registers over for the fade (BLDY starts at 16 and drops each frame), and inserts the
 * fade's task object. */
struct ChoiceScreen *choice_screen_init(struct ChoiceScreen *obj, u8 kind, const u8 *tag)
{
    struct Task *task;

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gChoiceScreenClass;
    obj->unk1C = 0;
    task = choice_screen_view_init(heap_new(sizeof(struct Task), 0, gHeapTagChoiceScreenView, 0), 8,
                                   gTaskTagChoiceScreenView);
    obj->drawTask = task;
    task->parent = &obj->task;
    obj->choice = 0;
    obj->darkness = 0x1000;
    obj->savedBldcnt = REG_BUF_BLDCNT;
    REG_BUF_BLDCNT = BLDCNT_TGT1_ALL | BLDCNT_EFFECT_DARKEN;
    obj->savedBldy = REG_BUF_BLDY;
    REG_BUF_BLDY = 0x10;
    REG_BUF_DISPCNT = DISPCNT_OBJ_1D_MAP | DISPCNT_BG0_ON | DISPCNT_OBJ_ON;
    return obj;
}

/* The choice the cursor is on */
s8 choice_screen_choice(struct ChoiceScreen *fade)
{
    return fade->choice;
}
