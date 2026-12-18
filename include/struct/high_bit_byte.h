#ifndef GUARD_STRUCT_HIGH_BIT_BYTE_H
#define GUARD_STRUCT_HIGH_BIT_BYTE_H

#include "global.h"

struct HighBitByte
{
    u8 low7 : 7;
    u8 high : 1;
};

#endif // GUARD_STRUCT_HIGH_BIT_BYTE_H
