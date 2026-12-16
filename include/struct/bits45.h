#ifndef GUARD_STRUCT_BITS45_H
#define GUARD_STRUCT_BITS45_H

#include "global.h"

/* bits 4-5 */
struct Bits45
{
    u8 lo4 : 4;
    u8 b45 : 2;
    u8 rest : 2;
};

#endif // GUARD_STRUCT_BITS45_H
