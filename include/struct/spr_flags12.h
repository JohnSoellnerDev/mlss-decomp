#ifndef GUARD_STRUCT_SPR_FLAGS12_H
#define GUARD_STRUCT_SPR_FLAGS12_H

#include "global.h"

struct SprFlags12
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 hidden : 1;
    u8 hi : 2;
};

#endif // GUARD_STRUCT_SPR_FLAGS12_H
