#ifndef GUARD_STRUCT_PARTY_H
#define GUARD_STRUCT_PARTY_H

#include "global.h"
#include "struct/bro_stats.h"

/* gParty: the two bros' records, the coins and how many of each item and gear row they carry
 * (worn gear included). */
struct Party
{
    struct BroStats bros[2];
    u8 filler78[0x7C - 0x78];
    u8 unk7C;
    u8 filler7D[0x84 - 0x7D];
    u8 unk84;
    u8 filler85[0x88 - 0x85];
    u16 coins;
    u8 items[0xAA - 0x8A];      /* per gItemTable entry: the amount carried (99 max, 0xFF: never had one) */
    u8 pieces[0xBA - 0xAA];     /* per gStringTable12 entry */
    u8 gearCCount[0xF2 - 0xBA]; /* per gRowTableC row */
    u8 gearCount[0x12A - 0xF2]; /* per gRowTable row */
    u8 gear8Count[0x40];        /* per gRowTable8 row */
};

#endif // GUARD_STRUCT_PARTY_H
