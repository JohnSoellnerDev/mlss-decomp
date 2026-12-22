#ifndef GUARD_STRUCT_LEVEL_UP_BUF_H
#define GUARD_STRUCT_LEVEL_UP_BUF_H

#include "global.h"

/* A hero's six stats (the 16-bit bit-fields store the value before working out the address, as the
 * game does) */
struct LevelUpStats
{
    u16 hp : 16;
    u16 bp : 16;
    u16 pow : 16;
    u16 def : 16;
    u16 speed : 16;
    u16 stache : 16;
};

/* gWorkBuf during the level-up screens: the six stats before the level-up, after it and the gains */
struct LevelUpBuf
{
    u8 filler0[0x8E10 - 0x0];

    union
    {
        struct LevelUpStats stat;
        u16 list[6];
    } before;

    u16 stats[6]; /* LEVELUP_STATS */
    u16 hpGain : 16;
    u16 bpGain : 16;
    u16 powGain : 16;
    u16 defGain : 16;
    u16 speedGain : 16;
    u16 stacheGain : 16;
};

#endif // GUARD_STRUCT_LEVEL_UP_BUF_H
