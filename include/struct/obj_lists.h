#ifndef GUARD_STRUCT_OBJ_LISTS_H
#define GUARD_STRUCT_OBJ_LISTS_H

#include "global.h"

struct ObjLists
{
    u8 filler0[0x38 - 0x0];
    struct OamNode *oamCur;
    u32 root;
};

#endif // GUARD_STRUCT_OBJ_LISTS_H
