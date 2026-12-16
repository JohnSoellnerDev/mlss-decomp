#ifndef GUARD_STRUCT_STAGE_BITS_H
#define GUARD_STRUCT_STAGE_BITS_H

#include "global.h"

struct StageBits
{
    u8 stage : 3;
    u8 : 2;
    u8 hi3 : 3;
};

#endif // GUARD_STRUCT_STAGE_BITS_H
