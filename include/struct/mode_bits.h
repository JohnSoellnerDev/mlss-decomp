#ifndef GUARD_STRUCT_MODE_BITS_H
#define GUARD_STRUCT_MODE_BITS_H

#include "global.h"

struct ModeBits
{
    u8 low3 : 3;
    u8 mode : 3;
    u8 rest : 2;
};

#endif // GUARD_STRUCT_MODE_BITS_H
