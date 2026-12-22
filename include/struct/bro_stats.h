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
    /* eight 6-bit flag sets at +8..+0xD; the pair moves copy bit 0 or 1 of a set and of the set three
     * further on into World.mode bits 6-7 */
    u32 flags0 : 6;
    u32 flags1 : 6;
    u32 flags2 : 6;
    u32 flags3 : 6;
    u32 flags4 : 6;
    u32 flags5Lo : 2; /* flag set 5 does not fit in the word: its low 2 bits here, */
    u32 flags5Hi : 4; /* its high 4 bits here */
    u32 flags6 : 6;
    u32 flags7 : 6;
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
    /* worn gear: slot 1 (gRowTableC row, or 0xFF), slot 0 (gRowTable row), slot 2 (gRowTable8 row) */
    u8 gear[3];
    u8 gearStat[5]; /* stat kinds of the worn gear's bonuses: slot 1's two, slot 0's two, slot 2's */
    u8 filler39[0x3C - 0x39];
};

#endif // GUARD_STRUCT_BRO_STATS_H
