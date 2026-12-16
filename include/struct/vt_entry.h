#ifndef GUARD_STRUCT_VT_ENTRY_H
#define GUARD_STRUCT_VT_ENTRY_H

#include "global.h"

/* Class table entry: an adjustment for `this` and the method. */
struct VtEntry
{
    s16 off;
    s16 index;
    void (*fn)(void *, u32);
};

#endif // GUARD_STRUCT_VT_ENTRY_H
