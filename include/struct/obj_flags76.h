#ifndef GUARD_STRUCT_OBJ_FLAGS76_H
#define GUARD_STRUCT_OBJ_FLAGS76_H

#include "global.h"

struct ObjFlags76
{
    u8 filler0[0x76 - 0x0];
    u8 bit0 : 1;
    u8 mode : 2;
    u8 mid : 3;
    u8 bit6 : 1;
    u8 bit7 : 1;
};

#endif // GUARD_STRUCT_OBJ_FLAGS76_H
