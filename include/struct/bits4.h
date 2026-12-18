#ifndef GUARD_STRUCT_BITS4_H
#define GUARD_STRUCT_BITS4_H

#include "global.h"

struct Bits4
{
    u8 low4 : 4;
    u8 bit4 : 1;
    u8 rest : 3;
};

#endif // GUARD_STRUCT_BITS4_H
