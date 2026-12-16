#ifndef GUARD_STRUCT_PART_FLAG_BITS_H
#define GUARD_STRUCT_PART_FLAG_BITS_H

#include "global.h"

/* PartObj's flag bytes as bits at their own offsets (so they are read and written with ldrb/strb) */
struct PartFlagBits
{
    u8 low : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
    u8 filler1[0x214 - 0x1];
    u8 mode214 : 3;
    u8 rest214 : 5;
    u8 filler215[0x33C - 0x215];
    u8 bit0_33C : 1;
    u8 bit1_33C : 1;
    u8 mode33C : 3; /* the body's saved mode214 */
    u8 bit5_33C : 1;
    u8 bit6_33C : 1;
    u8 bit7_33C : 1; /* mode33D holds the saved mode214 */
    u8 mode33D : 3;
    u8 rest33D : 5;
};

#endif // GUARD_STRUCT_PART_FLAG_BITS_H
