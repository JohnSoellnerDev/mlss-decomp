#ifndef GUARD_STRUCT_CAND_MGR_H
#define GUARD_STRUCT_CAND_MGR_H

#include "global.h"

struct CandMgr
{
    u8 filler0[0x8 - 0x0];
    u8 status08;
    u8 filler9[0xC - 0x9];
    u8 flags0C;
    u8 fillerD[0x58 - 0xD];
    struct ActorPart *slotTab[6];
    struct ActorPart *candA;
    struct ActorPart *candB;
    struct Actor *list78;
    struct ActorPart *cand7C;
    struct ActorPart *cur;
    struct ActorPart *target;
    u8 filler88[0x2BF - 0x88];
    u8 unk2BF;
    u8 filler2C0[0x2F9 - 0x2C0];
    u8 unk2F9; /* 1: a contacted part waits for its pose instead of linking to the partner */
    u8 filler2FA[0x2FC - 0x2FA];
};

#endif // GUARD_STRUCT_CAND_MGR_H
