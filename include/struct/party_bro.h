#ifndef GUARD_STRUCT_PARTY_BRO_H
#define GUARD_STRUCT_PARTY_BRO_H

#include "global.h"

/* One bro's record in gParty: his stats and the rows of the gear tables he wears. */
struct PartyBro
{
    u8 filler0[0xE - 0x0];
    u16 hp;
    u8 filler10[0x12 - 0x10];
    u16 unk12;
    u8 filler14[0x18 - 0x14];
    u16 unk18;
    u8 filler1A[0x1C - 0x1A];
    u16 unk1C;
    u8 filler1E[0x24 - 0x1E];
    u16 unk24;
    u8 filler26[0x31 - 0x26];
    u8 gearC31; /* gRowTableC id (0xFF: none) */
    u8 gear32; /* worn row of gRowTable */
    u8 gear8; /* worn row of gRowTable8 */
    u8 filler34[0x3C - 0x34];
};

#endif // GUARD_STRUCT_PARTY_BRO_H
