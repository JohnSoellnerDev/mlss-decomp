#ifndef GUARD_STRUCT_KEY_RAM_H
#define GUARD_STRUCT_KEY_RAM_H

#include "global.h"

struct KeyRam
{
    u8 filler0[0x28 - 0x0];
    u16 keys28;
    u16 held;
    u8 filler2C[0x2E - 0x2C];
    u16 keys2E;
    u8 filler30[0x78 - 0x30];
    u16 enable78;
    u16 setByGame7A;
    u16 oneFrame7C;
    u8 filler7E[0x8C0 - 0x7E];
    u8 lang8C0;
    u8 filler8C1;
};

#endif // GUARD_STRUCT_KEY_RAM_H
