#ifndef GUARD_STRUCT_BODY_FLAG_BITS_H
#define GUARD_STRUCT_BODY_FLAG_BITS_H

#include "global.h"

struct BodyFlagBits
{
    u8 lo5 : 5;
    u8 active : 1;
    u8 hi : 2;
};

#endif // GUARD_STRUCT_BODY_FLAG_BITS_H
