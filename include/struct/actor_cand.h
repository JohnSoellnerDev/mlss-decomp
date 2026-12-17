#ifndef GUARD_STRUCT_ACTOR_CAND_H
#define GUARD_STRUCT_ACTOR_CAND_H

#include "global.h"
#include "struct/actor.h"

struct ActorCand
{
    u8 filler0[0x8 - 0x0];
    struct Actor obj;
};

#endif // GUARD_STRUCT_ACTOR_CAND_H
