#ifndef GUARD_STRUCT_SYS_STATE_H
#define GUARD_STRUCT_SYS_STATE_H

#include "global.h"

struct SysState
{
    u8 filler0[0x2A - 0x0];
    u16 rawKeysPressed;
    u8 filler2C[0x3C - 0x2C];
    u16 keysHeld;
    u16 held;
    u8 filler40[0x880 - 0x40];
    u16 *oamPtr;
    u8 filler884[0x8C0 - 0x884];
    u8 lang;
    u8 filler8C1[0x8C4 - 0x8C1];
};

#endif // GUARD_STRUCT_SYS_STATE_H
