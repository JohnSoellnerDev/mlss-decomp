#ifndef GUARD_STRUCT_SYS_FLAGS888_H
#define GUARD_STRUCT_SYS_FLAGS888_H

#include "global.h"
#include "struct/sys_bits888.h"

/* gSys[0x888] */
struct SysFlags888
{
    u8 lo1 : 1;
    u8 mode : 2;
    u8 bit3 : 1;
    u32 oamHold : 1;
    u8 bit5 : 1;
    u8 bit6 : 1;
    u8 bit7 : 1;
    u32 tickOn : 1;
    u32 keyTimer : 4;
    u32 keyPeriod : 4;
    u32 unk17 : 15;
    u8 filler4[0x888 - 0x4];
    struct SysBits888 bits;
    u8 filler1111;
    struct SysBits888 bits88A;
    u8 filler199B;
    struct SysBits888 bits88C;
};

#endif // GUARD_STRUCT_SYS_FLAGS888_H
