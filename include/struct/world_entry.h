#ifndef GUARD_STRUCT_WORLD_ENTRY_H
#define GUARD_STRUCT_WORLD_ENTRY_H

#include "global.h"

struct LinkObj;

struct WorldEntry
{
    u8 filler0[0x54 - 0x0];
    void (*cb54)(struct LinkObj *);
    u8 filler58[0x7D - 0x58];
    u8 level7D;
    u8 filler7E[0x80 - 0x7E];
};

#endif // GUARD_STRUCT_WORLD_ENTRY_H
