#ifndef GUARD_STRUCT_ACTOR_FLAGS77_BYTE_H
#define GUARD_STRUCT_ACTOR_FLAGS77_BYTE_H

#include "global.h"

/* Actor.flags77 as bits */
struct ActorFlags77Bits
{
    u8 phase : 3;
    u8 unk77_3 : 1;
    u8 unk77_4 : 1;
    u8 unk77_5 : 1;
    u8 unk77_6 : 1;
    u8 unk77_7 : 1;
} __attribute__((packed));

union ActorFlags77Byte
{
    u8 byte;
    struct ActorFlags77Bits bits;
} __attribute__((packed));

#endif // GUARD_STRUCT_ACTOR_FLAGS77_BYTE_H
