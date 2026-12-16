#ifndef GUARD_STRUCT_BIT2_H
#define GUARD_STRUCT_BIT2_H

#include "global.h"

struct Bit2
{
    u8 lo2 : 2;
    u8 bit2 : 1;
    u8 rest : 5;
};

#endif // GUARD_STRUCT_BIT2_H
