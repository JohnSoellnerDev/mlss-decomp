#ifndef GUARD_STRUCT_LEVEL_UP_BUF_H
#define GUARD_STRUCT_LEVEL_UP_BUF_H

#include "global.h"

/* gWorkBuf during the level-up screens: the six stats before the level-up, after it and the gains */
struct LevelUpBuf
{
    u8 filler0[0x8E10 - 0x0];
    u16 before[6];
    u16 stats[6]; /* LEVELUP_STATS */
    u16 hpGain : 16;
    u16 bpGain : 16;
    u16 powGain : 16;
    u16 defGain : 16;
    u16 speedGain : 16;
    u16 stacheGain : 16;
};

#endif // GUARD_STRUCT_LEVEL_UP_BUF_H
