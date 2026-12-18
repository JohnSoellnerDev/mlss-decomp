#ifndef GUARD_STRUCT_BYTE_BITS_H
#define GUARD_STRUCT_BYTE_BITS_H

#include "global.h"

/* One byte as eight flag bits (for example gSys 0x88A-0x88C, TextboxObj.unk1C, the window byte at unk40). */
struct ByteBits
{
    u8 b0 : 1;
    u8 b1 : 1;
    u8 b2 : 1;
    u8 b3 : 1;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
} __attribute__((packed));

#endif // GUARD_STRUCT_BYTE_BITS_H
