#ifndef GUARD_STRUCT_OAM_ENTRY_H
#define GUARD_STRUCT_OAM_ENTRY_H

#include "global.h"

struct OamEntry
{
    u16 attr0;
    u16 attr1;
    u16 attr2;
    u16 unk6;
    u32 unk8;
    struct OamEntry *unkC;
    struct OamEntry *unk10;
};

#endif // GUARD_STRUCT_OAM_ENTRY_H
