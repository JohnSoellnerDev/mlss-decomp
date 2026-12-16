#ifndef GUARD_STRUCT_SUB_BITS12_H
#define GUARD_STRUCT_SUB_BITS12_H

#include "global.h"

struct SubBits12
{
    u8 b0 : 1;
    u8 mode : 2;
    u8 rest : 5;
    u8 filler1[0x12 - 0x1];
    u8 bit0 : 1;
    u8 pair12 : 2;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 hi3 : 3;
};

#endif // GUARD_STRUCT_SUB_BITS12_H
