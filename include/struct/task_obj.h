#ifndef GUARD_STRUCT_TASK_OBJ_H
#define GUARD_STRUCT_TASK_OBJ_H

#include "global.h"

struct TaskObj
{
    u8 filler0[0x14 - 0x0];
    void *owner14;
    const void *cb18;
    u8 filler1C[0xE8 - 0x1C];
    u32 unkE8;
    u8 fillerEC[0xF4 - 0xEC];
    u8 unkF4;
    u8 fillerF5[0xF8 - 0xF5];
};

#endif // GUARD_STRUCT_TASK_OBJ_H
