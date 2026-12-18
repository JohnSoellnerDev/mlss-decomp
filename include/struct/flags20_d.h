#ifndef GUARD_STRUCT_FLAGS20_D_H
#define GUARD_STRUCT_FLAGS20_D_H

#include "global.h"

struct Flags20D
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 high4 : 4;
} __attribute__((packed));

#endif // GUARD_STRUCT_FLAGS20_D_H
