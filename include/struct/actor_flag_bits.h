#ifndef GUARD_STRUCT_ACTOR_FLAG_BITS_H
#define GUARD_STRUCT_ACTOR_FLAG_BITS_H

#include "global.h"

struct ActorFlagBits
{
    u8 bit0 : 1;
    u8 low : 2;
    u8 bit3 : 1;
    u8 : 1;
    u8 bit5 : 1;
    u8 high : 2;
};

#endif // GUARD_STRUCT_ACTOR_FLAG_BITS_H
