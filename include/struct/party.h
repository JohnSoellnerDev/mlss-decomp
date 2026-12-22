#ifndef GUARD_STRUCT_PARTY_H
#define GUARD_STRUCT_PARTY_H

#include "global.h"
#include "struct/bro_stats.h"
#include "struct/party_sprite_rec.h"

/* index into gParty->bros */
#define PARTY_MARIO 0
#define PARTY_LUIGI 1

/* The record of the hero with this battle object (struct ActorPart, id -1: Mario, -2: Luigi). */
#define HERO_STATS(part) (gParty->bros - ((part)->id + 1))

/* gParty: the two bros' records, the coins and how many of each item and gear row they carry
 * (worn gear included), with the order the gear rows were got in (init_party_state, give_reward). */
struct Party
{
    struct BroStats bros[2];
    struct PartySpriteRec sprites[2]; /* gPartySpriteRecs points at them */
    u16 coins;                  /* 9999 max */
    u8 items[0xAA - 0x8A];      /* per gItemTable entry: the amount carried (99 max, 0xFF: never had one) */
    u8 pieces[0xB2 - 0xAA];     /* per gStringTable12 entry (99 max, 0xFF: never had one) */
    u8 flagBits[0xBA - 0xB2];   /* one bit per flag reward (give_reward kind 5) */
    u8 gearCCount[0xF2 - 0xBA]; /* per gRowTableC row (9 max, 0xFF: never had one) */
    u8 gearCount[0x12A - 0xF2]; /* per gRowTable row */
    u8 gear8Count[0x13A - 0x12A]; /* per gRowTable8 row */
    u8 gearCOrder[0x172 - 0x13A]; /* the gRowTableC rows in the order they were got (0xFF: none yet) */
    u8 gearOrder[0x1AA - 0x172];  /* the gRowTable rows in that order (the bros' worn rows first) */
    u8 gear8Order[0x1BA - 0x1AA]; /* the gRowTable8 rows in that order */
    u8 filler1BA[0x1BC - 0x1BA];
};

#endif // GUARD_STRUCT_PARTY_H
