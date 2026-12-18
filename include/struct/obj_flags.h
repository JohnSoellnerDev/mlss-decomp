#ifndef GUARD_STRUCT_OBJ_FLAGS_H
#define GUARD_STRUCT_OBJ_FLAGS_H

#include "global.h"

struct ObjFlags
{
    u8 filler0[0x20 - 0x0];
    u8 flags;
    u8 filler21[0xA0 - 0x21];
    u16 flagsA0;
    u8 fillerA2[0xFE - 0xA2];
    u16 level : 3;
    u16 restFE : 13;
};

#endif // GUARD_STRUCT_OBJ_FLAGS_H
