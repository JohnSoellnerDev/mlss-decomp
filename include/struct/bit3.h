#ifndef GUARD_STRUCT_BIT3_H
#define GUARD_STRUCT_BIT3_H

#include "global.h"

struct Bit3
{
    u8 lo3 : 3;
    u8 bit3 : 1;
    u8 rest : 4;
};

#endif // GUARD_STRUCT_BIT3_H
