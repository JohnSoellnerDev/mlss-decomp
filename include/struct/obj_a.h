#ifndef GUARD_STRUCT_OBJ_A_H
#define GUARD_STRUCT_OBJ_A_H

#include "global.h"

struct ObjA
{
    u8 filler0[0xA - 0x0];
    u16 unkA;
    struct VtA *vt;
};

#endif // GUARD_STRUCT_OBJ_A_H
