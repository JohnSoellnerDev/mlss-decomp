/* The list of tasks (class Task): what runs in every frame, by priority. */

#include "global.h"
#include "struct/sys.h"
#include "struct/task.h"
#include "system/heap.h"
#include "system/task.h"

/* Task.period has 4 bits. */
#define TASK_PERIOD_SIGN 8

/* Takes a task out of the list. */
Task::~Task()
{
    if (next != NULL)
        next->prev = prev;

    if (prev == NULL)
        gSys.listHead = next;
    else
        prev->next = next;

    gSys.taskCount--;
    if (gSys.current == this)
        gSys.current = NULL;
    if (gSys.iter == this)
        gSys.iter = next;
}

void Task::pause()
{
    active = 0;
    ranThisFrame = 1;
}

void Task::resume()
{
    active = 1;
    ranThisFrame = 1;
}

/* Links a task into the task list behind those of the same priority (lowest first). The task running now
   becomes its parent. */
Task::Task(u8 prio, const char *tag)
{
    u32 position = 0;
    Task *node = gSys.listHead;

    if (node == NULL)
    {
        /* the list is empty */
        gSys.listHead = this;
        prev = NULL;
        next = NULL;
    }
    else
    {
        /* go down the list until a task with a higher priority number comes */
        while (1)
        {
            if (node->prio > prio)
            {
                if (node->prev == NULL)
                {
                    gSys.listHead = this;
                    prev = NULL;
                }
                else
                {
                    node->prev->next = this;
                    prev = node->prev;
                }

                next = node;
                node->prev = this;
                break;
            }

            /* not found yet: go on to the next task */
            if (node->next != NULL)
            {
                node = node->next;
                position++;
                continue;
            }

            /* append at the end */
            node->next = this;
            prev = node;
            next = NULL;
            position++;
            break;
        }
    }

    parent = gSys.current;
    depth = position;
    state = 0;

    this->prio = prio;
    resume();

    /* by default the task runs once a frame */
    period = 1;
    periodCount = 0;
    runCount = 0;

    /* the four-letter tag is copied */
    for (s32 j = 0; j < 4; j++)
        this->tag[j] = tag[j];

    gSys.taskCount++;
}

/* Runs the active tasks. A task's period makes it run several times a frame or, if negative, only every
   -period frames. */
void run_tasks(void)
{
    if (gSys.listHead != NULL)
    {
        bool done;

        /* the loop repeats while a task still has a run to do this frame */
        do
        {
            done = true;

            /* the next task is kept first, in case the task removes itself */
            for (Task *task = gSys.listHead; task != NULL; task = gSys.iter)
            {
                gSys.iter = task->next;
                gSys.current = task;

                /* only active tasks run */
                if (task->active)
                {
                    if (!task->ranThisFrame)
                    {
                        s32 period = task->period;

                        /* a negative period: runs every -period frames */
                        if (period & TASK_PERIOD_SIGN)
                        {
                            if (++task->periodCount >= -period)
                            {
                                task->run();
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
                            /* a positive period: the task runs now, and again if more runs are due */
                            task->run();

                            if (gSys.current != NULL)
                            {
                                task->runCount++;

                                if (++task->periodCount >= task->period)
                                    task->ranThisFrame = 1;
                                else
                                    done = false;
                            }
                        }
                    }
                }
            }
        } while (!done);
    }

    /* at the end of the frame the flags are reset for the next frame */
    for (Task *node = gSys.listHead; node != NULL; node = node->next)
    {
        node->ranThisFrame = 0;
        if (!(node->period & TASK_PERIOD_SIGN))
            node->periodCount = 0;
    }
}

/* Pauses all tasks but those with the lowest and the highest priority. */
void tasks_pause_all(void)
{
    Task *task = gSys.listHead;

    for (; task != NULL; task = task->next)
    {
        if (task->prio != TASK_PRIO_FIRST && task->prio != TASK_PRIO_LAST)
        {
            task->pause();
        }
    }
}

void tasks_resume_all(void)
{
    for (Task *task = gSys.listHead; task != NULL; task = task->next)
    {
        task->resume();
    }
}

bool task_is_linked(Task *task)
{
    for (Task *node = gSys.listHead; node != NULL; node = node->next)
    {
        if (node == task)
            return true;
    }

    return false;
}
