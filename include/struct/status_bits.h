#ifndef GUARD_STRUCT_STATUS_BITS_H
#define GUARD_STRUCT_STATUS_BITS_H

#include "global.h"

struct StatusBits
{
    u8 lo4 : 4;
    u8 bit4 : 1;
    u8 hi3 : 3;
};

#endif // GUARD_STRUCT_STATUS_BITS_H
