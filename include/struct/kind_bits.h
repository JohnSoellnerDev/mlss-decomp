#ifndef GUARD_STRUCT_KIND_BITS_H
#define GUARD_STRUCT_KIND_BITS_H

#include "global.h"

struct KindBits
{
    u8 low : 5;
    u8 kind : 3;
};

#endif // GUARD_STRUCT_KIND_BITS_H
