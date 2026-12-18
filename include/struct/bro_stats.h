#ifndef GUARD_STRUCT_BRO_STATS_H
#define GUARD_STRUCT_BRO_STATS_H

#include "global.h"

/* A bro's stats in gParty (0x3C bytes each; 0: Mario, 1: Luigi). The first of each
 * max/stat pair is the bro's own value, the second the one in effect (assumed); the
 * four stats after BP are assumed to follow the game's order POW, DEF, SPEED, STACHE. */
struct BroStats
{
    u8 filler0[0x4 - 0x0];
    u32 exp : 24;
    u32 unk7 : 8;
    u8 filler8[0xE - 0x8];
    u16 hp; /* never above maxHp */
    u16 maxHpBase;
    u16 maxHp;
    u16 bp; /* never above maxBp */
    u16 maxBpBase;
    u16 maxBp;
    u16 powBase;
    u16 pow;
    u16 defBase;
    u16 def;
    u16 speedBase;
    u16 speed;
    u16 stacheBase;
    u16 stache;
    u16 unk2A; /* the stat hero setups copy into data->slotValue */
    u16 unk2C; /* the stat jump-orbit setups copy into data->slotValue */
    u8 filler2E[0x30 - 0x2E];
    u8 level;
    u8 gear[3]; /* worn gear: slot 1 (gRowTableC row, or 0xFF), slot 0 (gRowTable row), slot 2 (gRowTable8 row) */
    u8 gearStat[5]; /* stat kinds of the worn gear's bonuses: slot 1's two, slot 0's two, slot 2's */
    u8 filler39[0x3C - 0x39];
};

#endif // GUARD_STRUCT_BRO_STATS_H
