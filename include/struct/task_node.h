#ifndef GUARD_STRUCT_TASK_NODE_H
#define GUARD_STRUCT_TASK_NODE_H

#include "global.h"

/* A node in one of the task lists in TaskState (list40..list50). run_task_list calls fn(node) once per frame;
 *    a node whose fn is 0 is taken off its list and returned to freeList. */
struct TaskNode
{
    struct TaskNode *next;
    void (*fn)(struct TaskNode *); /* per-frame callback */
    void *obj; /* object the callback works on */
    void *data;
    u16 timer;
    u8 filler12[0x18 - 0x12];
    void *desc;
};

#endif // GUARD_STRUCT_TASK_NODE_H
