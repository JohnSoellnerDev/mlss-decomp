#ifndef GUARD_STRUCT_ACTOR_WORLD_H
#define GUARD_STRUCT_ACTOR_WORLD_H

#include "global.h"

struct ActorWorld
{
    u8 filler0[0x58 - 0x0];
    u8 *partners[8];
};

#endif // GUARD_STRUCT_ACTOR_WORLD_H
