#ifndef GUARD_STRUCT_BITS20_A_H
#define GUARD_STRUCT_BITS20_A_H

#include "global.h"

/* Room.flags20A (the low byte of the halfword at 0x20A) */
struct Bits20A
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 rest : 6;
    u8 filler1[0x20A - 0x1];
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 hi5 : 5;
};

#endif // GUARD_STRUCT_BITS20_A_H
