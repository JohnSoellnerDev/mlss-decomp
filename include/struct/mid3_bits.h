#ifndef GUARD_STRUCT_MID3_BITS_H
#define GUARD_STRUCT_MID3_BITS_H

#include "global.h"

/* bits 2-4 */
struct Mid3Bits
{
    u8 lo2 : 2;
    u8 mid3 : 3;
    u8 rest : 3;
};

#endif // GUARD_STRUCT_MID3_BITS_H
