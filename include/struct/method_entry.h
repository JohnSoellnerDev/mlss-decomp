#ifndef GUARD_STRUCT_METHOD_ENTRY_H
#define GUARD_STRUCT_METHOD_ENTRY_H

#include "global.h"

struct MethodEntry
{
    s16 offset;
    u16 unk2;
    void (*fn)(void *, u32);
};

#endif // GUARD_STRUCT_METHOD_ENTRY_H
