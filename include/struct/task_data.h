#ifndef GUARD_STRUCT_TASK_DATA_H
#define GUARD_STRUCT_TASK_DATA_H

#include "global.h"

struct TaskData
{
    u8 b[4];
    s32 posX;
    s32 posY;
    u8 fillerC[0x16 - 0xC];
    u16 count;
    s16 posZ;
    u8 filler1A[0x1C - 0x1A];
};

#endif // GUARD_STRUCT_TASK_DATA_H
