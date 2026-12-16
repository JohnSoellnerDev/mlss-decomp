#ifndef GUARD_STRUCT_SYS_BITS888_H
#define GUARD_STRUCT_SYS_BITS888_H

#include "global.h"

/* gSys + 0x888: bit 5 picks the palette bank (+1) of freshly loaded sprite records */
struct SysBits888
{
    u8 bit0 : 1;
    u8 bit1 : 1;
    u8 bit2 : 1;
    u8 bit3 : 1;
    u8 bit4 : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
    u8 filler1[0x888 - 0x1];
    u8 lo3 : 3;
    u8 oamBank : 1; /* which half of the double-buffered OAM copy (gSys + 0x80) is drawn into */
    u8 bit4_2 : 1;
    u8 bit5_2 : 1;
    u8 hi2 : 2;
};

#endif // GUARD_STRUCT_SYS_BITS888_H
