#ifndef GUARD_STRUCT_VT_SLOT_H
#define GUARD_STRUCT_VT_SLOT_H

#include "global.h"

/* A slot of the table at Enemy.methods: the function and the offset to add to the object. */
struct VtSlot
{
    s16 offset;
    u8 filler2[0x4 - 0x2];
    void (*fn)();
};

#endif // GUARD_STRUCT_VT_SLOT_H
