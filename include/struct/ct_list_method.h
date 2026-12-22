#ifndef GUARD_STRUCT_CT_LIST_METHOD_H
#define GUARD_STRUCT_CT_LIST_METHOD_H

#include "global.h"

struct FieldObj;

// A method slot of CtObj.vt338: the adjustment for `this`, then the function.
struct CtListMethod
{
    s16 thisOffset;
    u8 filler2[0x4 - 0x2];
    void (*fn)(void *, struct FieldObj **, s32, s32);
};

#endif // GUARD_STRUCT_CT_LIST_METHOD_H
