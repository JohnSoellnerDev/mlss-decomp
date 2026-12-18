#ifndef GUARD_STRUCT_FLAG_BITS56_H
#define GUARD_STRUCT_FLAG_BITS56_H

#include "global.h"

struct FlagBits56
{
    u8 lo5 : 5;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 rest : 1;
};

#endif // GUARD_STRUCT_FLAG_BITS56_H
