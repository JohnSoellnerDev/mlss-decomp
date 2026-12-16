#ifndef GUARD_STRUCT_BITS33_E_H
#define GUARD_STRUCT_BITS33_E_H

#include "global.h"

struct Bits33E
{
    u8 mode : 2;
    u8 b2 : 1;
    u8 : 1;
    u8 b4 : 1;
    u8 rest : 3;
};

#endif // GUARD_STRUCT_BITS33_E_H
