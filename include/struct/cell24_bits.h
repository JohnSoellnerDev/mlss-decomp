#ifndef GUARD_STRUCT_CELL24_BITS_H
#define GUARD_STRUCT_CELL24_BITS_H

#include "global.h"

/* bits 0-2 of the sub object byte +0x24 */
struct Cell24Bits
{
    u8 filler0[0x24 - 0x0];
    u8 lo3 : 3;
    u8 rest : 5;
};

#endif // GUARD_STRUCT_CELL24_BITS_H
