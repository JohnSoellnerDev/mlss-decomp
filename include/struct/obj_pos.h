#ifndef GUARD_STRUCT_OBJ_POS_H
#define GUARD_STRUCT_OBJ_POS_H

#include "global.h"

/* An object's position in 24.8 fixed point (x, then y), as obj_ofs_addr returns it. */
struct ObjPos
{
    s32 x;
    s32 y;
};

#endif // GUARD_STRUCT_OBJ_POS_H
