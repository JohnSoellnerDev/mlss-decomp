#ifndef GUARD_STRUCT_PARTY_STATE_H
#define GUARD_STRUCT_PARTY_STATE_H

#include "global.h"
#include "struct/party_member.h"

struct PartyState
{
    struct PartyMember members[2];
    u16 unk78[8];
    u16 unk88;
    u8 unk8A[32];
    u8 unkAA[8];
    u8 unkB2[8];
    u8 unkBA[56];
    u8 unkF2[56];
    u8 unk12A[16];
    u8 unk13A[56];
    u8 unk172[56];
    u8 unk1AA[16];
    u8 filler1BA[0x1BC - 0x1BA];
};

#endif // GUARD_STRUCT_PARTY_STATE_H
