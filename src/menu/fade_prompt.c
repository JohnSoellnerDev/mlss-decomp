/* Fade-in prompt with its two-choice cursor. */

#include "global.h"
#include "menu/fade_prompt.h"
#include "system/agb_main.h"
#include "struct/sys.h"
#include "globals.h"

extern const u8 gFadeClass[];
extern const u8 gTaskRemoveClass[];
extern const u8 gHeapTagHdrw[];
extern const u8 gHeapTagHasd[];

/* One frame of the fade prompt: fades the screen in from black (darkness, written to the BLDY shadow),
 * moves the two-choice cursor (choice) with Up and Down, wrapping round, and ends the fade
 * (fade_end) on A with the cursor on choice 1, or on Select. */
void fade_tick(struct Fade *obj)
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
                fade_end(obj);
            }
        }
    }
    if ((gSys.keys[0].pressed & SELECT_BUTTON) != 0)
    {
        fade_end(obj);
    }
}

/* Empty task callback: does nothing. Used where a task class needs a method that must not act. */
void task_remove_noop(void)
{
}

/* Destructor of the prompt's draw task. */
void obj_callback_18_task_remove(struct Task *task, u32 flags)
{
    task->vtable = gTaskRemoveClass;
    task_remove(task, flags);
}

/* Constructor of the prompt's draw task. */
struct Task *obj_callback_18_task_insert(struct Task *task, u8 kind, const u8 *tag)
{
    task_insert(task, kind, tag);
    task->vtable = gTaskRemoveClass;
    return task;
}

/* Ends a fade: restores the BLDCNT and BLDY shadows to their values from before fade_start, drops the
 * fade's task callback and removes the fade task. */
void fade_end(struct Fade *fade)
{
    REG_BUF_BLDCNT = fade->savedBldcnt;
    REG_BUF_BLDY = fade->savedBldy;
    if (fade->drawTask != NULL)
    {
        obj_callback_18_task_remove(fade->drawTask, 3);
    }
    fade->drawTask = NULL;
    if (fade != NULL)
    {
        fade->task.vtable = gFadeClass;
        task_remove(&fade->task, 3);
    }
}

/* Destructor of the prompt. */
void obj_callback_18_remove_de60(struct Fade *fade, u32 flags)
{
    fade->task.vtable = gFadeClass;
    task_remove(&fade->task, flags);
}

/* Starts a screen fade-in: saves the current BLDCNT and BLDY values in obj for fade_end to restore,
 * takes the blend registers over for the fade (BLDY starts at 16 and drops each frame), and inserts the
 * fade's task object. */
struct Fade *fade_start(struct Fade *obj, u8 kind, const u8 *tag)
{
    struct Task *task;

    task_insert(&obj->task, kind, tag);
    obj->task.vtable = gFadeClass;
    obj->unk1C = 0;
    task = obj_callback_18_task_insert(heap_alloc2(sizeof(struct Task), 0, gHeapTagHdrw, 0), 8, gHeapTagHasd);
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
s8 get_s8_28(struct Fade *fade)
{
    return fade->choice;
}
