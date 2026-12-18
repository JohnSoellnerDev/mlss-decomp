#ifndef GUARD_STRUCT_SYS_KEYS78_H
#define GUARD_STRUCT_SYS_KEYS78_H

#include "global.h"

/* gSys + 0x78: the enabled keys (as in hero/hero_follow.c) */
struct SysKeys78
{
    u8 filler0[0x78 - 0x0];
    u16 keyEnable : 10;
};

#endif // GUARD_STRUCT_SYS_KEYS78_H
