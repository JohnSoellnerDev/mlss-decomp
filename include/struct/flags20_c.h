#ifndef GUARD_STRUCT_FLAGS20_C_H
#define GUARD_STRUCT_FLAGS20_C_H

#include "global.h"

/* flag byte at 0x20C */
struct Flags20C
{
    u8 b0 : 1;
    u8 mid : 3;
    u8 b4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

#endif // GUARD_STRUCT_FLAGS20_C_H
