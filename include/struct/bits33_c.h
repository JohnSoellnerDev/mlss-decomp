#ifndef GUARD_STRUCT_BITS33_C_H
#define GUARD_STRUCT_BITS33_C_H

#include "global.h"

/* unk33C bits 0-6: the index of the entry (obj->subs) the part touches */
struct Bits33C
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 mid3 : 3;
    u8 bit6 : 1;
    u8 bit7 : 1;
    u8 filler1[0x33C - 0x1];
    s8 index : 7;
    u8 bit7_2 : 1;
};

#endif // GUARD_STRUCT_BITS33_C_H
