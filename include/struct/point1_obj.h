#ifndef GUARD_STRUCT_POINT1_OBJ_H
#define GUARD_STRUCT_POINT1_OBJ_H

#include "global.h"

struct Point1Obj
{
    u8 filler0[0x8 - 0x0];
    struct ObjRecord *rec;
    u32 *data;
    u8 filler10[0x12 - 0x10];
    s16 posX;
    s16 posY;
    s16 posZ;
    u8 filler18[0x1B - 0x18];
    u8 flags;
};

#endif // GUARD_STRUCT_POINT1_OBJ_H
