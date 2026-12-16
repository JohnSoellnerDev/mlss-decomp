#ifndef GUARD_STRUCT_BIT6_BYTE_H
#define GUARD_STRUCT_BIT6_BYTE_H

#include "global.h"

struct Bit6Byte
{
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 rest : 1;
};

#endif // GUARD_STRUCT_BIT6_BYTE_H
