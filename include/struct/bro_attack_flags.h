#ifndef GUARD_STRUCT_BRO_ATTACK_FLAGS_H
#define GUARD_STRUCT_BRO_ATTACK_FLAGS_H

#include "global.h"

/* A bro's record in gParty (struct BroStats) as its bros-attack flags: the attacks' levels, and three
   6-bit "open" sets and three "done" sets packed without gaps (the fourth set crosses a word boundary). */
struct BroAttackFlags
{
    u32 levels0; /* 2 bits per bros attack: its level (World.brosLevels) */
    u8 filler4[4];
    u32 lo : 12;
    u32 open0 : 6;
    u32 open1 : 6;
    u32 open2 : 6;
    u32 done0 : 6;
    u32 done1 : 6;
    u32 done2 : 6;
    u32 hi : 16;
    u8 filler10[0x3C - 0x10];
} __attribute__((packed, aligned(4)));

#endif // GUARD_STRUCT_BRO_ATTACK_FLAGS_H
