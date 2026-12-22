#ifndef GUARD_STRUCT_TASK_OBJ_H
#define GUARD_STRUCT_TASK_OBJ_H

#include "global.h"
#include "struct/task.h"

struct TaskObj
{
    struct Task task;
    u8 filler1C[0xE8 - 0x1C];
    u32 unkE8;
    u8 fillerEC[0xF4 - 0xEC];
    u8 unkF4;
    u8 fillerF5[0xF8 - 0xF5];
};

#endif // GUARD_STRUCT_TASK_OBJ_H
