#ifndef GUARD_STRUCT_BITS11_H
#define GUARD_STRUCT_BITS11_H

#include "global.h"

struct Bits11
{
    u8 low : 2;
    u8 mode : 2;
    u8 bit4 : 1;
    u8 hi3 : 3;
};

#endif // GUARD_STRUCT_BITS11_H
