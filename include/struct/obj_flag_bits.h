#ifndef GUARD_STRUCT_OBJ_FLAG_BITS_H
#define GUARD_STRUCT_OBJ_FLAG_BITS_H

#include "global.h"

struct ObjFlagBits
{
    u8 phase : 3;
    u8 unk3 : 2;
    u8 switchA : 1;
    u8 switchB : 1;
    u8 unk7 : 1;
};

#endif // GUARD_STRUCT_OBJ_FLAG_BITS_H
