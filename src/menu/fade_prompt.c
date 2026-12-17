/* Fade-in prompt with its two-choice cursor. */

#include "global.h"
#include "struct/task_obj.h"
#include "struct/fade.h"
#include "structs.h"
#include "menu/fade_prompt.h"
#include "system/agb_main.h"

extern u16 gUnk_02000050[];
extern u16 gUnk_02000054;
extern u16 gSys[];
extern const u8 gFadeClass[];
extern const u8 gTaskRemoveClass[];
extern const u8 gHeapTagHdrw[];
extern const u8 gHeapTagHasd[];

/* One frame of the fade prompt: fades the screen in from black (unk2E, written to the BLDY shadow),
 * moves the two-choice cursor (unk28) with Up and Down, wrapping round, and ends the fade
 * (fade_end) on A with the cursor on choice 1, or on Select. */
void fade_tick(struct Fade *obj)
{
    s32 down;
    u16 newKeys;
    u16 up;
    s32 cursor;
    s8 choice;

    if (obj->unk2E != 0)
    {
        obj->unk2E -= 0x10;
        gUnk_02000054 = *(vu16 *)&obj->unk2E >> 8;
    }
    newKeys = ((struct SysKeys2A *)gSys)->keys;
    up = newKeys & DPAD_UP;
    if (up != 0)
    {
        cursor = obj->unk28 - 1;
        obj->unk28 = cursor;
        if ((cursor << 24) < 0)
        {
            obj->unk28 = 1;
        }
    }
    else
    {
        down = DPAD_DOWN;
        down &= newKeys;
        if (down)
        {
            cursor = obj->unk28 + 1;
            obj->unk28 = cursor;
            if ((s8)cursor > 1)
            {
                // up is 0 here: wrap round to the first choice
                obj->unk28 = up;
            }
        }
    }
    if ((((struct SysKeys2A *)gSys)->keys & A_BUTTON) != 0)
    {
        choice = obj->unk28;
        if (choice != 0)
        {
            if (choice == 1)
            {
                fade_end(obj);
            }
        }
    }
    if ((((struct SysKeys2A *)gSys)->keys & SELECT_BUTTON) != 0)
    {
        fade_end(obj);
    }
}

/* Empty task callback: does nothing. Used where a task class needs a method that must not act. */
void task_remove_noop(void)
{
}

void obj_callback_18_task_remove(struct TaskObj *obj, u32 flags)
{
    // Sets the object's callback at 0x18 to gTaskRemoveClass, then removes it from the task list
    // (flags bit 0 also frees it).
    obj->cb18 = gTaskRemoveClass;
    task_remove((struct ListNode *)obj, flags);
}

/* Inserts the task object at priority kind and points its cb18 callback at gTaskRemoveClass, so the
 * object's removal runs the cleanup. The tag argument is not used. Returns obj. */
struct TaskObj *obj_callback_18_task_insert(struct TaskObj *obj, u8 kind, const void *tag)
{
    task_insert((struct ListNode *)obj, kind, (u8 *)tag);
    obj->cb18 = gTaskRemoveClass;
    return obj;
}

/* Ends a fade: restores the BLDCNT and BLDY shadows to their values from before fade_start, drops the
 * fade's task callback and removes the fade task. */
void fade_end(struct Fade *fade)
{
    register vu16 *shadow asm("r1");

    shadow = gUnk_02000050;
    *shadow = fade->unk2C;
    shadow += 2;
    *shadow = fade->unk2A;
    if (fade->unk24 != 0)
    {
        obj_callback_18_task_remove(fade->unk24, 3);
    }
    fade->unk24 = 0;
    if (fade != 0)
    {
        fade->cb18 = gFadeClass;
        task_remove((struct ListNode *)fade, 3);
    }
}

/* Points the object's callback at gFadeClass and removes it from the task list (kind: the list kind
 * task_remove takes). Same as the end of fade_end, for an object that is not the fade itself. */
void obj_callback_18_remove_de60(struct TaskObj *obj, u32 kind)
{
    obj->cb18 = gFadeClass;
    task_remove((struct ListNode *)obj, kind);
}

/* Starts a screen fade-in: saves the current BLDCNT and BLDY values in obj for fade_end to restore,
 * takes the blend registers over for the fade (BLDY starts at 16 and drops each frame), and inserts the
 * fade's task object. */
struct Fade *fade_start(struct Fade *obj, u8 kind, u8 *data)
{
    struct TaskObj *task;
    register vu16 *shadow asm("r1");

    task_insert((struct ListNode *)obj, kind, data);
    obj->cb18 = gFadeClass;
    obj->unk1C = 0;
    task = obj_callback_18_task_insert(heap_alloc2(0x1C, 0, gHeapTagHdrw, 0), 8, gHeapTagHasd);
    obj->unk24 = task;
    task->owner14 = obj;
    obj->unk28 = 0;
    obj->unk2E = 0x1000;
    shadow = gUnk_02000050;
    obj->unk2C = *shadow;
    *shadow = 0xFF;
    shadow += 2;
    obj->unk2A = *shadow;
    *shadow = 0x10;
    shadow -= 0x2A;
    *shadow = 0x1140;
    return obj;
}

/* Returns the signed byte at offset 0x28 of an object. */
s8 get_s8_28(u8 *obj)
{
    return *(s8 *)(obj + 0x28);
}
