#ifndef GUARD_STRUCT_VT_OBJ_REF_H
#define GUARD_STRUCT_VT_OBJ_REF_H

#include "global.h"

struct VtObjRef
{
    u8 filler0[0xA - 0x0];
    u16 unkA;
    struct VtA *vt;
};

#endif // GUARD_STRUCT_VT_OBJ_REF_H
