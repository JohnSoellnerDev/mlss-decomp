#ifndef GUARD_STRUCT_ACTOR_FLAGS77_H
#define GUARD_STRUCT_ACTOR_FLAGS77_H

#include "global.h"

/* ActorObj.mode (+0x77) as bits, as a view of the whole object. */
struct ActorFlags77
{
    u8 unk0 : 5;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 unk7 : 1;
    u8 filler1[0x77 - 0x1];
    u8 lo5 : 5;
    u8 bit5_2 : 1;
    u8 bit6_2 : 1;
    u8 bit7 : 1;
};

#endif // GUARD_STRUCT_ACTOR_FLAGS77_H
