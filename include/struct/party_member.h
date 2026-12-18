#ifndef GUARD_STRUCT_PARTY_MEMBER_H
#define GUARD_STRUCT_PARTY_MEMBER_H

#include "global.h"

/* One bro's record in gParty (0x3C bytes, as in menu/party_stats.c). */
struct PartyMember
{
    u8 filler0[0x4 - 0x0];
    u32 exp : 24;
    u32 hi : 8;
    u8 filler8[0xE - 0x8];
    u16 hp; /* never above hpMax */
    u16 hpMaxBase; /* hpMax without gear */
    u16 hpMax;
    u16 bp; /* never above bpMax */
    u16 bpMaxBase; /* bpMax without gear */
    u16 bpMax;
    u16 unk1A; /* unk1C without gear */
    u16 unk1C; /* POW, DEF, SPEED and STACHE are presumably these four */
    u16 unk1E; /* unk20 without gear */
    u16 stat20;
    u16 unk22; /* unk24 without gear */
    u16 unk24;
    u16 unk26; /* unk28 without gear */
    u16 stat28;
    u8 filler2A[0x2C - 0x2A];
    u16 unk2C; /* bros_orbit copies it into the hero part's damageScale */
    u8 filler2E[0x30 - 0x2E];
    u8 level;
    u8 unk31; /* a gRowTableC row, or 0xFF */
    u8 unk32; /* a gRowTable row */
    u8 filler33[0x35 - 0x33];
    u8 unk35;
    u8 unk36;
    u8 unk37;
    u8 unk38;
    u8 filler39[0x3C - 0x39];
};

#endif // GUARD_STRUCT_PARTY_MEMBER_H
