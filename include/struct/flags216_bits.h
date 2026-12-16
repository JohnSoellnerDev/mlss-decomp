#ifndef GUARD_STRUCT_FLAGS216_BITS_H
#define GUARD_STRUCT_FLAGS216_BITS_H

#include "global.h"

/* flags216 bits 2-4: the facing mode copied from the sprite entry word (see decode_coord_mode) */
struct Flags216Bits
{
    u8 lo6 : 6;
    u8 entry : 1;
    u8 b7 : 1;
    u8 filler1[0x216 - 0x1];
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 dirMode : 2;
    u8 allDirsDrawn : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

#endif // GUARD_STRUCT_FLAGS216_BITS_H
