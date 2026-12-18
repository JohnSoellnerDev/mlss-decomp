#ifndef GUARD_STRUCT_CT_METHOD_H
#define GUARD_STRUCT_CT_METHOD_H

#include "global.h"

struct CtMethod
{
    s16 thisOffset;
    u8 filler2[0x4 - 0x2];
    void (*fn)(void *);
};

#endif // GUARD_STRUCT_CT_METHOD_H
