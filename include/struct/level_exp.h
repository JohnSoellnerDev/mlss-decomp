#ifndef GUARD_STRUCT_LEVEL_EXP_H
#define GUARD_STRUCT_LEVEL_EXP_H

#include "global.h"

/* One level of gLevelExpTable (99 per bro, 12 bytes): the stat gains of reaching it and the
   experience the next level needs. */
struct LevelExp
{
    u8 inc[6];      /* stat gains: HP, BP, POW, SPEED, STACHE, DEF */
    u32 exp : 24;   /* the experience the next level needs */
    u8 filler9[3];
} __attribute__((packed, aligned(2)));

#endif // GUARD_STRUCT_LEVEL_EXP_H
