#ifndef GUARD_STRUCT_FLAGS8_H
#define GUARD_STRUCT_FLAGS8_H

#include "global.h"

struct Flags8
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
} __attribute__((packed));

#endif // GUARD_STRUCT_FLAGS8_H
