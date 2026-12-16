#ifndef GUARD_STRUCT_PARTY_DATA_H
#define GUARD_STRUCT_PARTY_DATA_H

#include "global.h"
#include "struct/party_bro.h"

/* The party data gParty points to (as menu_redraw_step reads it). */
struct PartyData
{
    struct PartyBro bros[2];
    u8 filler78[0x88 - 0x78];
    u16 unk88;
    u8 items8A[48]; /* per gItemTable entry: count (99 max) */
    u8 gearCCount[56]; /* per gRowTableC entry */
    u8 gearCount[56]; /* per gRowTable entry */
    u8 gear8Count[64];
};

#endif // GUARD_STRUCT_PARTY_DATA_H
