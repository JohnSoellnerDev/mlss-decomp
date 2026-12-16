#ifndef GUARD_STRUCT_ACTOR_CANDS_H
#define GUARD_STRUCT_ACTOR_CANDS_H

#include "global.h"

struct ActorCands
{
    u8 filler0[0x58 - 0x0];
    u32 actors[6];
    struct ActorCand *cand70;
    struct ActorCand *cand74;
    u8 filler78[0x24C - 0x78];
    u32 item;
};

#endif // GUARD_STRUCT_ACTOR_CANDS_H
