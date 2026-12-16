#ifndef GUARD_STRUCT_ACTION_FLAG_BITS_H
#define GUARD_STRUCT_ACTION_FLAG_BITS_H

#include "global.h"

struct ActionFlagBits
{
    u8 bit0 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u8 high : 4;
};

#endif // GUARD_STRUCT_ACTION_FLAG_BITS_H
