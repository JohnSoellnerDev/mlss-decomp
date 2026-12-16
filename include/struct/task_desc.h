#ifndef GUARD_STRUCT_TASK_DESC_H
#define GUARD_STRUCT_TASK_DESC_H

#include "global.h"

/* What a task's desc (ListNode.desc) points at */
struct TaskDesc
{
    u32 unk0;
    u32 unk4;
    s16 thisOffset;
    u16 unkA;
    void (*run)(void *);
};

#endif // GUARD_STRUCT_TASK_DESC_H
