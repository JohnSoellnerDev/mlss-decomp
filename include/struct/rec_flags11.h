#ifndef GUARD_STRUCT_REC_FLAGS11_H
#define GUARD_STRUCT_REC_FLAGS11_H

#include "global.h"

struct RecFlags11
{
    u8 lo2 : 2;
    u8 mid2 : 2;
    u8 b4 : 1;
    u8 b5 : 1;
    u8 b6 : 1;
    u8 b7 : 1;
    u8 filler1[0x11 - 0x1];
    u8 lo6 : 6;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

#endif // GUARD_STRUCT_REC_FLAGS11_H
