#ifndef GUARD_STRUCT_TASK_H
#define GUARD_STRUCT_TASK_H

#include "global.h"

/* A task of the main loop's scheduler: every object that run_tasks runs once a frame starts with one.
 * task_insert fills it in and links it into the list at gSys.listHead, task_remove takes it out. */
struct Task
{
    u8 state;             /* 0 at first; for the object's own use */
    u8 prio;              /* the list is kept sorted by it, lowest first */
    u16 active : 1;       /* run_tasks only runs active tasks */
    u16 ranThisFrame : 1; /* set once the task has run this frame */
    s16 period : 4;       /* n > 0: runs n times a frame, n < 0: once every -n frames */
    u16 periodCount : 4;  /* run_tasks' counter for period */
    u16 depth : 6;        /* position in the list when it was inserted */
    u32 runCount;         /* times run */
    u8 tag[4];
    struct Task *prev;
    struct Task *next;
    struct Task *parent;  /* the task that was running when this one was inserted */
    const void *vtable;   /* the object's class: struct TaskDesc, for most objects struct TaskClass */
};

/* The class table (GCC 2 vtable) of a plain task. Each method has the offset of its object in front. */
struct TaskDesc
{
    u32 unk0;
    u32 unk4;
    s16 thisOffset;
    u16 unkA;
    void (*run)(void *);
};

/* The class table of an object that starts with a task */
struct TaskClass
{
    struct TaskDesc base;
    s16 destroyOffset;
    u16 unk12;
    void (*destroy)(void *obj, u32 flags);
};

/* Destroys the object a task belongs to and frees it. */
static inline void task_delete(struct Task *task)
{
    const struct TaskClass *vt = task->vtable;

    vt->destroy((u8 *)task + vt->destroyOffset, 3);
}

#endif /* GUARD_STRUCT_TASK_H */
