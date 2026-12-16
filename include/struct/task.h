#ifndef GUARD_STRUCT_TASK_H
#define GUARD_STRUCT_TASK_H

#include "global.h"

struct Task
{
    struct Task *next;
    u32 fn;
    u8 *data;
    struct PopupNode *node;
    u16 timer;
    u16 unk12;
    u16 unk14;
    u16 unk16;
};

#endif // GUARD_STRUCT_TASK_H
