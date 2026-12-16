#ifndef GUARD_STRUCT_ACTION_BITS_H
#define GUARD_STRUCT_ACTION_BITS_H

#include "global.h"

struct ActionBits
{
    u8 low : 1;
    u8 mode : 2;
    u8 high : 5;
    u8 filler1[0x76 - 0x1];
    u8 unk76_0 : 1;
    u8 unk76 : 2;
    u8 unk76_3 : 5;
};

#endif // GUARD_STRUCT_ACTION_BITS_H
