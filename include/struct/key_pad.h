#ifndef GUARD_STRUCT_KEY_PAD_H
#define GUARD_STRUCT_KEY_PAD_H

#include "global.h"

struct KeyPad
{
    u8 filler0[0x28 - 0x0];
    u16 keys;
    u16 keys2A;
    u8 filler2C[0x3E - 0x2C];
    u16 unk3E;
    u8 filler40[0x8C0 - 0x40];
    u8 lang8C0;
    u8 filler8C1;
};

#endif // GUARD_STRUCT_KEY_PAD_H
