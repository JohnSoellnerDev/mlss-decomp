/* The list of tasks (struct Task): what runs in every frame, by priority. */

#include "global.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "system/heap.h"
#include "system/task.h"

/* Links a task into the task list behind those of the same priority (lowest first). The task running now
   becomes its parent. */
struct Task *task_insert(struct Task *task, u8 prio, const u8 *tag)
{
    struct Task *node;
    u32 position;
    s32 j;

    task->vtable = &gDefaultTaskDesc;
    position = 0;
    node = gSys.listHead;
    if (node == NULL)
    {
        /* the list is empty */
        gSys.listHead = task;
        task->prev = NULL;
        task->next = NULL;
    }
    else
    {
        while (1)
        {
            if (node->prio > prio)
            {
                if (node->prev == NULL)
                {
                    gSys.listHead = task;
                    task->prev = NULL;
                }
                else
                {
                    node->prev->next = task;
                    task->prev = node->prev;
                }
                task->next = node;
                node->prev = task;
                break;
            }
            if (node->next != NULL)
            {
                node = node->next;
                position++;
                continue;
            }
            /* append at the end */
            node->next = task;
            task->prev = node;
            task->next = NULL;
            position++;
            break;
        }
    }
    task->parent = gSys.current;
    task->depth = position;
    task->state = 0;
    task->prio = prio;
    task->active = 1;
    task->ranThisFrame = 1;
    task->period = 1;
    task->periodCount = 0;
    task->runCount = 0;
    for (j = 0; j < 4; j++)
        task->tag[j] = tag[j];
    gSys.taskCount++;
    return task;
}

/* Runs the active tasks. A task's period makes it run several times a frame or, if negative, only every
   -period frames. */
void run_tasks(void)
{
    struct Task *task;
    const struct TaskDesc *desc;
    u32 done;
    s32 period;
    struct Task *node;

    if (gSys.listHead != NULL)
    {
        do
        {
            done = TRUE;
            for (task = gSys.listHead; task != NULL; task = gSys.iter)
            {
                gSys.iter = task->next;
                gSys.current = task;
                if (task->active)
                {
                    if (!task->ranThisFrame)
                    {
                        period = task->period;
                        if (period & 8)
                        {
                            if (++task->periodCount >= -period)
                            {
                                desc = task->vtable;
                                desc->run.fn((u8 *)task + desc->run.thisOffset);
                                task->periodCount = 0;
                            }
                            if (gSys.current != NULL)
                            {
                                task->runCount++;
                                task->ranThisFrame = 1;
                            }
                        }
                        else
                        {
                            desc = task->vtable;
                            desc->run.fn((u8 *)task + desc->run.thisOffset);
                            if (gSys.current != NULL)
                            {
                                task->runCount++;
                                if (++task->periodCount >= task->period)
                                    task->ranThisFrame = 1;
                                else
                                    done = FALSE;
                            }
                        }
                    }
                }
            }
        } while (!done);
    }
    for (node = gSys.listHead; node != NULL; node = node->next)
    {
        node->ranThisFrame = 0;
        if (!(node->period & 8))
            node->periodCount = 0;
    }
}

bool task_is_linked(struct Task *task)
{
    struct Task *node;

    for (node = gSys.listHead; node != NULL; node = node->next)
    {
        if (node == task)
            return true;
    }
    return false;
}

void tasks_resume_all(void)
{
    struct Task *task;

    for (task = gSys.listHead; task != NULL; task = task->next)
    {
        task->active = 1;
        task->ranThisFrame = 1;
    }
}

/* Pauses all tasks but those with the lowest and the highest priority. */
void tasks_pause_all(void)
{
    struct Task *task = gSys.listHead;

    for (; task != NULL; task = task->next)
    {
        if (task->prio != 0 && task->prio != 0xFF)
        {
            task->active = 0;
            task->ranThisFrame = 1;
        }
    }
}

void task_resume(struct Task *task)
{
    task->active = 1;
    task->ranThisFrame = 1;
}

void task_pause(struct Task *task)
{
    task->active = 0;
    task->ranThisFrame = 1;
}

/* Takes a task out of the list; flags bit 0 frees it. */
void task_remove(struct Task *task, u32 flags)
{
    task->vtable = &gDefaultTaskDesc;
    if (task->next != NULL)
        task->next->prev = task->prev;
    if (task->prev == NULL)
        gSys.listHead = task->next;
    else
        task->prev->next = task->next;
    gSys.taskCount--;
    if (gSys.current == task)
        gSys.current = NULL;
    if (gSys.iter == task)
        gSys.iter = task->next;
    if ((flags & 1) != 0)
        heap_delete(task);
}
